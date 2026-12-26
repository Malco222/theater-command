// A raid by night that he flies himself, as it looks (AIR-SCENE.md item 200, the row flyNight). Brian, 25 December 2026,
// "keep going" to the idea "Fly the night raid": "searchlights sweeping, colored target flares falling, bombers seen as black
// shapes against the burning city".
//
// What the lights do, and when, stands in Battle/AirNight (engine-free). Here:
//  - NightRead, as the battle opens: whether it is one, and the night's light by its moon and cloud (AirNight::LightOf). From
//    then on AAirBattle::TowardSun says the way to the moon, and LightTheBattle, the smoke and the clouds take the night's shares.
//  - NightSky, as the table is put away: the haze's own dim light, a sky as dark as the lens wants it, the moon and the real
//    stars (Battle/SeaNightDome, the sea battles' own); NightLens: the lens opened, with a grade of its own.
//  - NightStep, after EVERY S.Show.Advance: the searchlights, the flares, the guns; and the fires the first crews start,
//    handed to the burning city (CityStruck). NightBomb: a bomb on the ground, for its flash and its fire bombs.
//  - NightBuild, once the frame's eye is set: the stars carried with it, the few lamps that light what is near them, and the
//    lights' shapes for that eye, laid on a worker straight in the chip's own format; NightShow, at the frame's end: sent, each
//    kind a mesh (UTheaterPuffMesh, the effects kit's lean one).
// Looks only: nothing the rules count reads any of it. By day, or with the row off, nothing here runs.
// "-TheaterAirPlainNight" draws a night raid as any battle's night was before.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirNight.h"
#include "Battle/AirSky.h"
#include "Battle/AirStage.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Campaign/CampaignBattleLook.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Effects/TheaterPuffMesh.h"
#include "Engine/Scene.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TheaterCommand.h"

#include <cmath>
#include <vector>

namespace AirNightParts
{
	/** The meshes, by what is in them: the beams; the fire bombs on the ground; and the soft and the hard lights, those under
	 * the clouds and those over them. */
	enum Mesh : int32
	{
		Beams,
		FireBombs,
		LowSoft,
		LowHard,
		HighSoft,
		HighHard,
		Meshes
	};
	/** The most pieces of each a frame (the test raid's most: 2,016 of beams, 2,400 of fire bombs, some 3,000 of the rest). */
	static constexpr int32 Room[Meshes] = { 2400, 4800, 8000, 6000, 8000, 6000 };
	/** Their places among the see-through things, seen from over the clouds and from under them (DrawSky's order: from over,
	 * the ground's smoke -20, the clouds -10 and -5, the air's smoke 0; from under, the air's smoke -30, the clouds -20 and
	 * -15, the ground's smoke -10). The beams' own paint is drawn after them all. */
	static constexpr int32 Over[Meshes] = { 3, -21, -19, -19, 1, 1 };
	static constexpr int32 Under[Meshes] = { 3, -11, -9, -9, -29, -29 };
	/** A lamp's candelas, reach and colour count only when they have moved by more than this share. */
	static constexpr float Same = 0.01f;

	static FLinearColor Of(const AirNight::Ink& Ink)
	{
		return FLinearColor(static_cast<float>(Ink.R), static_cast<float>(Ink.G), static_cast<float>(Ink.B));
	}
}

void AAirBattle::NightRead(const std::vector<AirShow::Group>& First)
{
	FAirBattleState& S = *State;
	NightEnd(); // (a battle begun before, on this scene)
	S.bNightLit = S.Board.bNight && S.Board.Dark.bGiven && S.Board.StageKey.empty() && !FParse::Param(FCommandLine::Get(), TEXT("TheaterAirPlainNight"));
	if (!S.bNightLit)
	{
		return;
	}
	float Moon = static_cast<float>(S.Board.Dark.Moon);
	FParse::Value(FCommandLine::Get(), TEXT("TheaterAirMoon="), Moon); // (for the pictures: 0 none, 1 full)
	S.NightRig = AirNight::LightOf(Moon, S.Board.Cloud.Cover);
	S.NightLens = -1.0f;
	S.NightStarts = 0;
	S.NightInX = 0.0;
	S.NightInY = 1.0;
	for (const AirShow::Group& Raid : First)
	{
		const double X = S.Board.TargetX - Raid.X, Y = S.Board.TargetY - Raid.Y, Far = std::hypot(X, Y);
		if (!Raid.bFighter && Raid.Side == 0 && Far > 1000.0)
		{
			S.NightInX = X / Far;
			S.NightInY = Y / Far;
			break;
		}
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: a raid by night (\"Fly the night raid\", flyNight): %d searchlight batteries, the moon %.2f, cloud over %.2f of the sky; the key %.3f of the day's, the sky's light %.3f, the lens %+.2f stops, contrast %.2f (-TheaterAirPlainNight: as before)."),
		S.Board.Dark.Lamps, Moon, S.Board.Cloud.Cover, S.NightRig.Key, S.NightRig.Sky, S.NightRig.Stops, S.NightRig.Contrast);
}

FLinearColor AAirBattle::NightSmoke() const
{
	return State.IsValid() && State->bNightLit ? AirNightParts::Of(State->NightRig.Smoke) : FLinearColor::White;
}

FLinearColor AAirBattle::CloudLight() const
{
	if (!State.IsValid() || !State->Board.bNight)
	{
		return FLinearColor::White;
	}
	return State->bNightLit ? AirNightParts::Of(State->NightRig.Cloud) : FLinearColor(0.12f, 0.13f, 0.17f);
}

void AAirBattle::NightSky(UDirectionalLightComponent& Key)
{
	FAirBattleState& S = *State;
	if (!S.bNightLit)
	{
		return;
	}
	// (the sky is lit by the key, so it is given back as much as the moon's own light took: Rig.Air of the day's stands. The
	// day's disc is put out: the moon and her phase stand on the stars' dome)
	BattleLook::AirSkyDim(S.NightRig.Air / FMath::Max(S.NightRig.Key, 1e-3));
	Key.AtmosphereSunDiskColorScale = FLinearColor::Black;
	Key.MarkRenderStateDirty();
	for (const FKeptHaze& Kept : KeptHazes)
	{
		if (UExponentialHeightFogComponent* Fog = Kept.Haze.Get())
		{
			Fog->SetFogInscatteringColor(AirNightParts::Of(S.NightRig.Haze));
		}
	}
	SeaNightSky::When When;
	When.Lat = std::isfinite(S.Board.Latitude) ? S.Board.Latitude : 52.0;
	When.Lon = std::isfinite(S.Board.Longitude) ? S.Board.Longitude : 10.0;
	When.Year = S.Board.Year;
	When.Month = FMath::Clamp(S.Board.Month + 1, 1, 12); // (the feed's months count from 0)
	const FVector Way = TowardSun().GetSafeNormal(); // (the moon's: north, east, up, as the stars' dome has them)
	When.bMoon = S.Board.Dark.Moon > 0.02;
	When.MoonLit = FMath::Clamp(S.Board.Dark.Moon, 0.0, 1.0);
	When.MoonUp = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Way.Z, -1.0, 1.0)));
	When.MoonFrom = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)) + 360.0, 360.0);
	if (S.NightDome.Open(FSeaNightDome::FRoom{ this, Root.Get(), UnitsPerMetre }, When, 1.0))
	{
		// (no star left out for the clouds: they are drawn before the stars)
		S.NightDome.SetSeeing(0.0, S.NightRig.Stars);
		S.NightDome.SetExposure(S.NightRig.Stops);
	}
	// What the lights are told of the place, once its sky is laid and before the first frame.
	AirNight::Scene::Place Place;
	Place.X = S.Board.TargetX;
	Place.Y = S.Board.TargetY;
	Place.Guns = S.Board.FlakR;
	Place.Lamps = S.Board.Dark.Lamps;
	Place.Cover = S.Sky.Sky.CoverLaid();
	Place.CloudTop = S.Sky.DeckTop;
	Place.Seed = S.SkyPlace.Seed;
	Place.InX = S.NightInX;
	Place.InY = S.NightInY;
	S.Night.Ground = S.Show.Ground;
	S.Night.Clear = [Here = &S](const AirShow::Vec& From, const AirShow::Vec& To)
	{
		return AirNight::ClearTo(Here->Sky, Here->Sky.DriftAt(Here->Show.AirNow()), From, To);
	};
	S.Night.Begin(Place);
}

void AAirBattle::NightLens(FPostProcessSettings& Lens) const
{
	const AirNight::Rig& Rig = State->NightRig;
	if (FParse::Param(FCommandLine::Get(), TEXT("TheaterNoBattleGrade")))
	{
		return;
	}
	Lens.bOverride_AutoExposureBias = true;
	Lens.AutoExposureBias += static_cast<float>(Rig.Stops);
	Lens.bOverride_ColorContrast = true;
	Lens.ColorContrast = FVector4(Rig.Contrast, Rig.Contrast, Rig.Contrast, 1.0);
	Lens.bOverride_ColorSaturationShadows = true;
	Lens.ColorSaturationShadows = FVector4(Rig.Darks, Rig.Darks, Rig.Darks, 1.0);
	Lens.bOverride_ColorSaturationMidtones = true;
	Lens.ColorSaturationMidtones = FVector4(Rig.Middles, Rig.Middles, Rig.Middles, 1.0);
	Lens.bOverride_ColorGain = true;
	Lens.ColorGain = FVector4(Rig.Red, 1.0, Rig.Blue, 1.0);
}

void AAirBattle::NightStep()
{
	FAirBattleState& S = *State;
	if (!S.bNightLit || !S.Night.IsOn())
	{
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_NightStep);
	const double Now = S.Show.AirNow();
	std::vector<AirShow::Vec> Alight;
	const std::vector<AirCityFire::Fire>& Fires = S.City.Fires();
	for (size_t K = 0; K < S.CityLit && K < Fires.size(); ++K)
	{
		Alight.push_back(AirShow::Vec(Fires[K].X, Fires[K].Y, S.Show.Ground ? S.Show.Ground(Fires[K].X, Fires[K].Y) : 0.0));
	}
	S.Night.SetFires(Alight);
	S.Night.Step(Now, S.Show, S.Desk.Head().Night);
	for (const AirNight::Start& Each : S.Night.Started(Now))
	{
		// (the first crews' fire bombs: a place alight for the first bombers, by the burning city's own reckoning)
		CityStruck(Now, Each.X, Each.Y, Each.Kilograms, BombGround(Each.X, Each.Y));
		if (++S.NightStarts == 1)
		{
			UE_LOG(LogTheater, Display, TEXT("Air battle: the first target flares are down at air %.1f s, and the fires with them."), Now);
		}
	}
}

void AAirBattle::NightBomb(double Now, double X, double Y, bool bFirst)
{
	if (State->bNightLit && State->Night.IsOn())
	{
		State->Night.BombDown(Now, X, Y, bFirst);
	}
}

bool AAirBattle::NightMesh()
{
	using namespace AirNightParts;
	if (NightMeshes.Num() == Meshes)
	{
		return true;
	}
	if (NightMeshes.Num() > 0)
	{
		return false; // (tried once: a paint is missing, and the log has said so)
	}
	UMaterialInterface* Beam = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Beam.M_Beam"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Glow.M_Glow"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Beam || !Glow)
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: M_Beam or M_Glow is missing (run Tools/build_content.sh): the night raid has its darkness and its fires, but no searchlights and no flares."));
		NightMeshes.Add(nullptr);
		return false;
	}
	for (int32 Which = 0; Which < Meshes; ++Which)
	{
		// (in the world's own places, never in shadow or collision, with room for so many pieces of four points: as the
		// vapor trails' mesh is, AirBattleVapour.cpp)
		UTheaterPuffMesh* Mesh = NewObject<UTheaterPuffMesh>(this, MakeUniqueObjectName(this, UTheaterPuffMesh::StaticClass(), TEXT("AirNightLights")));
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
		Points.SetNumZeroed(Room[Which] * 4);
		TArray<int32> Triangles;
		Triangles.Reserve(Room[Which] * 6);
		for (int32 Piece = 0; Piece < Room[Which]; ++Piece)
		{
			const int32 A = Piece * 4;
			Triangles.Append({ A, A + 1, A + 2, A, A + 2, A + 3 });
		}
		Mesh->CreateMeshSection(0, Points, Triangles, TArray<FVector>(), TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		const double Strength = Which == Beams ? AirNight::ShaftTop : Which == LowSoft || Which == HighSoft ? AirNight::GlowTop : AirNight::HeartTop;
		UMaterialInstanceDynamic* Ink = UMaterialInstanceDynamic::Create(Which == Beams ? Beam : Glow, Mesh);
		Ink->SetScalarParameterValue(TEXT("Strength"), static_cast<float>(Strength));
		Mesh->SetMaterial(0, Ink);
		Mesh->SetVisibility(false);
		NightMeshes.Add(Mesh);
	}
	return true;
}

void AAirBattle::NightBuild()
{
	using namespace AirNightParts;
	FAirBattleState& S = *State;
	if (!S.bNightLit || !Eye || bNightLaying)
	{
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_NightBegin);
	const FVector EyeAt = Eye->GetActorLocation();
	const float Lens = Eye->GetCameraComponent()->FieldOfView;
	// The stars: laid for the lens at its first frame and whenever it has changed enough to show in a star's size (each
	// zoom's end, not each frame of it), carried with the eye between.
	if (S.NightDome.IsOn())
	{
		if (S.NightLens < 0.0f || FMath::Abs(Lens - S.NightLens) > 0.12f * S.NightLens)
		{
			S.NightDome.Lay(Lens, EyeAt);
			S.NightLens = Lens;
		}
		else
		{
			S.NightDome.Follow(EyeAt);
		}
	}
	if (!S.Night.IsOn())
	{
		return;
	}
	// The lamps that light what is near them, by candelas, shadowless: the beams' on the bomber they hold, the flares',
	// and the burning city's own on its streets.
	int32 Spots = 0, Points = 0;
	const auto Set = [this](ULocalLightComponent& Lamp, const AirNight::Lamp& Want)
	{
		const float Candela = static_cast<float>(Want.Candela * FMath::Square(UnitsPerMetre / 100.0)), Reach = static_cast<float>(Want.Reach * UnitsPerMetre);
		Lamp.SetWorldLocation(World(Want.At.X, Want.At.Y, Want.At.Z));
		if (!Lamp.GetLightColor().Equals(Of(Want.Colour), Same))
		{
			Lamp.SetLightColor(Of(Want.Colour));
		}
		if (!FMath::IsNearlyEqual(Lamp.AttenuationRadius, Reach, Same * Reach))
		{
			Lamp.SetAttenuationRadius(Reach);
		}
		if (!FMath::IsNearlyEqual(Lamp.Intensity, Candela, Same * Candela))
		{
			Lamp.SetIntensity(Candela);
		}
		if (!Lamp.IsVisible())
		{
			Lamp.SetVisibility(true);
		}
	};
	const auto Made = [this](ULocalLightComponent* Lamp)
	{
		// (as FSeaNight's lamps: shadowless, by candelas, falling off as the square)
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetupAttachment(Root);
		Lamp->SetUsingAbsoluteLocation(true);
		Lamp->SetUsingAbsoluteRotation(true);
		Lamp->SetCastShadows(false);
		Lamp->IntensityUnits = ELightUnits::Candelas;
		Lamp->SetSpecularScale(0.5f);
		Lamp->SetIntensity(0.0f);
	};
	for (const AirNight::Lamp& Want : S.Night.Lamps())
	{
		if (Want.Way.Length() > 0.5)
		{
			if (Spots == NightSpots.Num())
			{
				USpotLightComponent* Lamp = NewObject<USpotLightComponent>(this);
				Made(Lamp);
				Lamp->bUseInverseSquaredFalloff = true;
				Lamp->SetInnerConeAngle(1.6f);
				Lamp->SetOuterConeAngle(3.2f);
				Lamp->RegisterComponent();
				NightSpots.Add(Lamp);
			}
			USpotLightComponent& Lamp = *NightSpots[Spots++];
			Set(Lamp, Want);
			Lamp.SetWorldRotation(FVector(Want.Way.Y, Want.Way.X, Want.Way.Z).Rotation());
		}
		else
		{
			if (Points == NightPoints.Num())
			{
				UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
				Made(Lamp);
				Lamp->bUseInverseSquaredFalloff = true;
				Lamp->RegisterComponent();
				NightPoints.Add(Lamp);
			}
			Set(*NightPoints[Points++], Want);
		}
	}
	for (int32 K = Spots; K < NightSpots.Num(); ++K)
	{
		NightSpots[K]->SetVisibility(false);
	}
	for (int32 K = Points; K < NightPoints.Num(); ++K)
	{
		NightPoints[K]->SetVisibility(false);
	}
	if (!NightMesh())
	{
		return;
	}
	// The lights' shapes for this eye, on a worker: nothing changes the lights until the next frame's step, and NightShow
	// waits for it in this one.
	const double Pixel = 2.0 * FMath::Tan(FMath::DegreesToRadians(0.5 * FMath::Clamp(static_cast<double>(Lens), 2.0, 160.0))) / FSeaNightDome::InternalWidth(GetWorld());
	const double Base = S.Sky.Base > 0.0 ? S.Sky.Base : 1e9;
	NightFrames.Reset();
	for (const TObjectPtr<UTheaterPuffMesh>& Mesh : NightMeshes)
	{
		NightFrames.Add(Mesh->Spare());
	}
	bNightLaying = true;
	NightLaying = UE::Tasks::Launch(TEXT("Air battle: the night's lights"), [Keep = State, Frames = NightFrames, Seen = AirShow::Vec(EyeAt.Y / UnitsPerMetre, EyeAt.X / UnitsPerMetre, EyeAt.Z / UnitsPerMetre),
		Pixel, Base, Units = static_cast<double>(UnitsPerMetre)]()
	{
		const AirNight::Scene& Night = Keep->Night;
		AirNight::Laid Shapes;
		for (int32 Which = 0; Which < Meshes; ++Which)
		{
			Shapes.Points.clear();
			switch (Which)
			{
			case Beams: AirNight::LayShafts(Night.Shafts(), Seen, Shapes); break;
			case FireBombs: AirNight::LaySpots(Night.Embers(), Seen, Pixel, AirNight::HeartTop, Shapes); break;
			case LowSoft: AirNight::LaySpots(Night.Glows(), Seen, Pixel, AirNight::GlowTop, Shapes, -1e9, Base); break;
			case LowHard: AirNight::LaySpots(Night.Hearts(), Seen, Pixel, AirNight::HeartTop, Shapes, -1e9, Base); break;
			case HighSoft: AirNight::LaySpots(Night.Glows(), Seen, Pixel, AirNight::GlowTop, Shapes, Base); break;
			default: AirNight::LaySpots(Night.Hearts(), Seen, Pixel, AirNight::HeartTop, Shapes, Base); break;
			}
			FTheaterPuffFrame& Frame = *Frames[Which];
			const int32 Pieces = FMath::Min(static_cast<int32>(Shapes.Pieces()), Room[Which]);
			Frame.Open(Pieces, 4, false);
			FBox Round(ForceInit);
			for (int32 Point = 0; Point < Pieces * 4; ++Point)
			{
				const AirNight::Laid::Point& P = Shapes.Points[static_cast<size_t>(Point)];
				const FVector At(P.Y * Units, P.X * Units, P.Z * Units);
				Round += At;
				Frame.Places[Point] = FVector3f(At);
				Frame.Colours[Point] = FColor(P.R, P.G, P.B, P.A);
			}
			Frame.Round = Round;
		}
	});
}

void AAirBattle::NightShow()
{
	using namespace AirNightParts;
	if (!bNightLaying)
	{
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_NightEnd);
	NightLaying.Wait();
	NightLaying = UE::Tasks::FTask();
	bNightLaying = false;
	for (int32 Which = 0; Which < Meshes; ++Which)
	{
		UTheaterPuffMesh* Mesh = NightMeshes[Which];
		const FTheaterPuffFrameRef Frame = MoveTemp(NightFrames[Which]);
		// (once there are any the mesh stands, and an empty frame draws nothing: hidden and shown again it would be made anew)
		if (Frame->Puffs <= 0 && !Mesh->IsVisible())
		{
			continue;
		}
		Mesh->Send(Frame, Frame->Round, Room[Which]);
		if (!Mesh->IsVisible())
		{
			Mesh->SetVisibility(true);
		}
		const int32 Order = SkyOrder == 2 ? Under[Which] : Over[Which];
		if (Mesh->TranslucencySortPriority != Order)
		{
			Mesh->SetTranslucentSortPriority(Order);
		}
	}
	NightFrames.Reset();
}

void AAirBattle::NightEnd()
{
	if (bNightLaying)
	{
		NightLaying.Wait();
		NightLaying = UE::Tasks::FTask();
		bNightLaying = false;
	}
	NightFrames.Reset();
	for (const TObjectPtr<UTheaterPuffMesh>& Mesh : NightMeshes)
	{
		if (Mesh)
		{
			Mesh->SetVisibility(false);
		}
	}
	for (const TObjectPtr<USpotLightComponent>& Lamp : NightSpots)
	{
		if (Lamp)
		{
			Lamp->SetVisibility(false);
		}
	}
	for (const TObjectPtr<UPointLightComponent>& Lamp : NightPoints)
	{
		if (Lamp)
		{
			Lamp->SetVisibility(false);
		}
	}
	if (State.IsValid())
	{
		State->NightDome.Close();
		State->Night = AirNight::Scene();
		State->bNightLit = false;
	}
}
