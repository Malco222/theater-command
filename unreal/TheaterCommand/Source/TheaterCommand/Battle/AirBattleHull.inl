// The new B-17 as the scene draws her close to (the row "flyB17New", AIR-SCENE.md item 120; Brian, 22 December 2026: "can
// you redo the b-17 bombers to see what it would look like in opus 5.6 now? the graphics look a lot better"). Included by
// AirBattle.cpp alone: the shapes (AirParts::FShape and the map that keeps them) are its own.
//
// Her file (Content/Models/Hull/B17New.json) is a model file as any other: every rule, mark, gun, bay door, airscrew and
// far copy is read from it as from the finer B-17's, whose place she takes (AirShow::FileOf). What changes is her near
// shape: in place of its sections she hangs meshes of her own, wearing painted sheets (Battle/AirHull, which makes them
// once for every one of her, each with three levels): her body, her two bay doors, and, with the row flyGunsTurn, each
// turret, its guns and each hand gun apart, turned as those rows turn theirs. The paint the scene lays on her near shape,
// her country's stars, her number and a group's earned colours, is laid on the skin that is seen, on the pool's threads,
// and made a mesh over her body's.
//
// Off, B17NewRead says nothing and leaves AirShow::NewB17 false, no HullInks are made, and nothing else here does anything:
// the aircraft are made and drawn as before.

#pragma once

#include "Battle/AirGlass.h"
#include "Battle/AirHull.h"
#include "Components/StaticMeshComponent.h"

namespace AirParts
{
	/** Her file, under Content/Models, as AirShow::FileOf names it with the row on. */
	static const TCHAR* const HullKind = TEXT("Hull/B17New");
	/** HullInks' places: her two sheets, the same two under laid paint, and her glass. */
	static constexpr int32 HullSkin = 0, HullPainted = 2, HullGlass = 4, HullInksAll = 5;
	/** How far over her skin a strike is laid, metres: over the coats of a star too (AirHullPack::LiftOf), and over what a
	 * further level strays. */
	static constexpr double HullStrikeLiftM = 0.024;
	/** Frames between one bomber's own marks made a mesh and the next's. */
	static constexpr uint64 HullOwnEvery = 4;

	/** Her near shape, where Shape is one of hers as her file has it (its points in the engine's units, never sized). */
	static const FShape* HullShapeOf(const FString& Shape)
	{
		const FShape* Near = Shapes().Find(Shape);
		return Near && Near->Kind == HullKind && Near->Fit == 1.0 && Near->Points.Num() > 0 ? Near : nullptr;
	}
}

void AAirBattle::B17NewRead()
{
	AirShow::SetNewB17(false);
	HullInks.Reset();
	HullMeshes.Reset();
	HullInkMeshes.Reset();
	HullNames.Reset();
	HullLayings.Reset();
	HullOwns.Reset();
	HullOwnFrom = 0;
	HullTones.Reset();
	bHullTried = false;
	HullSkyWas = FLinearColor(-1.0f, -1.0f, -1.0f);
	HullBelowWas = FLinearColor(-1.0f, -1.0f, -1.0f);
	HullSunWas = FLinearColor(0.0f, 0.0f, 0.0f, -1.0f);
	if (!State)
	{
		return;
	}
	State->B17NewOn = 0;
	if (!FLandLive::RuleNow(TEXT("flyB17New")))
	{
		return;
	}
	if (State->B17FineOn != 1)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: new B-17: on, but the Finer B-17 is off, so the older B-17 flies (the new one takes the finer one's place)."));
		return;
	}
	// (all of her or none: her model, her meshes' file, her sheets and the materials they are worn on)
	const auto Refuse = [this](const FString& Why)
	{
		HullInks.Reset();
		UE_LOG(LogTheater, Warning, TEXT("Air battle: new B-17: on, but %s: today's finer B-17 flies in her place."), *Why);
	};
	if (!FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Models") / (FString(AirParts::HullKind) + TEXT(".json"))))
	{
		Refuse(TEXT("Content/Models/Hull/B17New.json is not in the build"));
		return;
	}
	FString Why;
	const AirHull::FPackRef Pack = AirHull::Read(Why);
	if (!Pack.IsValid())
	{
		Refuse(Why);
		return;
	}
	const auto InkOf = [this](const TCHAR* Name, const TCHAR* Sentinel, float Edition) -> UMaterialInstanceDynamic*
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Materials/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		UMaterialInstanceDynamic* Ink = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
		// (the stale-asset sentinel, never set by the game: one built before this build's nodes holds another)
		return Ink && FMath::Abs(Ink->K2_GetScalarParameterValue(Sentinel) - Edition) <= 0.001f ? Ink : nullptr;
	};
	for (int32 K = 0; K < AirParts::HullGlass; ++K)
	{
		const TCHAR* const Name = K < AirParts::HullPainted ? TEXT("M_AirHull") : TEXT("M_AirHullInk");
		UMaterialInstanceDynamic* Ink = InkOf(Name, TEXT("HullEdition"), AirHull::Edition);
		if (!Ink)
		{
			Refuse(FString::Printf(TEXT("/Game/Campaign/Materials/%s is missing or older than this build (run TC_REBUILD=%s Tools/build_content.sh with the editor closed)"), Name, Name));
			return;
		}
		for (const TCHAR* Kind : { TEXT("Colour"), TEXT("Normal"), TEXT("Finish") })
		{
			const FString Sheet = FString::Printf(TEXT("T_B17New_%s_%s"), K % 2 == 0 ? TEXT("A") : TEXT("B"), Kind);
			UTexture2D* Picture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Textures/Air/%s.%s"), *Sheet, *Sheet), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Picture)
			{
				Refuse(FString::Printf(TEXT("/Game/Campaign/Textures/Air/%s is missing (run TC_REBUILD=M_AirHull Tools/build_content.sh with the editor closed)"), *Sheet));
				return;
			}
			Ink->SetTextureParameterValue(Kind, Picture);
		}
		HullInks.Add(Ink);
	}
	UMaterialInstanceDynamic* Pane = InkOf(TEXT("M_AirGlass"), TEXT("GlassEdition"), static_cast<float>(AirGlass::Edition));
	if (!Pane)
	{
		Refuse(TEXT("/Game/Campaign/Materials/M_AirGlass is missing or older than this build (run TC_REBUILD=M_AirGlass Tools/build_content.sh with the editor closed)"));
		return;
	}
	const AirGlass::Tune PaneLook = AirGlass::Tune();
	Pane->SetScalarParameterValue(TEXT("GlassVeil"), static_cast<float>(PaneLook.Veil));
	Pane->SetScalarParameterValue(TEXT("GlassFace"), static_cast<float>(PaneLook.Face));
	Pane->SetScalarParameterValue(TEXT("GlassRim"), static_cast<float>(PaneLook.Rim));
	HullInks.Add(Pane);
	State->B17NewOn = 1;
	AirShow::SetNewB17(true);
	const AirHullPack::Group* Body = Pack->Hull.Find("body");
	int32 Triangles[AirHullPack::Levels] = {};
	for (int32 L = 0; L < AirHullPack::Levels; ++L)
	{
		for (int32 Kind = 0; Body && Kind < AirHullPack::Kinds; ++Kind)
		{
			Triangles[L] += static_cast<int32>(Body->Of[L][Kind].Corners.size() / 3);
		}
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: new B-17: on (the Battle rules card's New B-17, or -TheaterAirB17New): %d parts on two painted sheets, her body %d triangles close to, %d from %.0f m and %d from %.0f m; at most %d of her drawn close to in a battle (-TheaterAirB17FineNear=N)."),
		static_cast<int32>(Pack->Hull.Groups.size()), Triangles[0], Triangles[1], AirHull::LevelFromM[1], Triangles[2], AirHull::LevelFromM[2], HullNearMost());
}

int32 AAirBattle::HullNearMost()
{
	// (every one of her draws the same meshes, so one more near costs her parts' draws and no memory: more of a box may be
	// close to than of the finer B-17, each of whose near shapes is a copy of its own)
	static const int32 Most = []()
	{
		int32 Asked = 24;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterAirB17FineNear="), Asked);
		return FMath::Clamp(Asked, 0, 1000);
	}();
	return Most;
}

bool AAirBattle::HullReady()
{
	if (!State || State->B17NewOn != 1 || HullInks.Num() != AirParts::HullInksAll)
	{
		return false;
	}
	if (bHullTried)
	{
		return HullMeshes.Num() > 0;
	}
	bHullTried = true;
	const double Began = FPlatformTime::Seconds();
	// (flat paint's finish where the glare guard falls back to it, and the fill's mirror: every aircraft ink's)
	AirHull::FLook Look;
	FString LookAsked;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirHullLook="), LookAsked, false))
	{
		TArray<FString> Given;
		LookAsked.ParseIntoArray(Given, TEXT(","), false);
		float* const Numbers[] = { &Look.Floor, &Look.Spec, &Look.Tone, &Look.Marks, &Look.Through };
		for (int32 N = 0; N < FMath::Min(Given.Num(), static_cast<int32>(UE_ARRAY_COUNT(Numbers))); ++N)
		{
			if (!Given[N].IsEmpty())
			{
				*Numbers[N] = FMath::Clamp(FCString::Atof(*Given[N]), 0.0f, N < 2 ? 1.0f : 2.0f);
			}
		}
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: new B-17: her finish: no smoother than %.2f, throws back %.2f, tone %.2f, her marks %.2f, %.2f of the dirt through them (-TheaterAirHullLook=floor,spec,tone,marks,through)."), Look.Floor, Look.Spec, Look.Tone, Look.Marks, Look.Through);
	for (int32 K = 0; K < AirParts::HullGlass; ++K)
	{
		HullInks[K]->SetScalarParameterValue(TEXT("Roughness"), PaintRoughness);
		HullInks[K]->SetScalarParameterValue(TEXT("SheenFloor"), Look.Floor);
		HullInks[K]->SetScalarParameterValue(TEXT("SheenSpec"), Look.Spec);
		HullInks[K]->SetScalarParameterValue(TEXT("HullTone"), K < AirParts::HullPainted ? Look.Tone : Look.Marks);
		HullInks[K]->SetScalarParameterValue(TEXT("InkThrough"), Look.Through); // (M_AirHullInk's: the painted sheets have none)
		HullInks[K]->SetScalarParameterValue(TEXT("Specular"), PaintSpecular);
		HullInks[K]->SetScalarParameterValue(TEXT("FillMirror"), State->SkyFillOn == 1 && bPlaneInksAir ? static_cast<float>(FillMirror) : 0.0f);
	}
	for (int32 T = 1; T < AirHullOwn::Tones; ++T)
	{
		for (int32 K = 0; K < AirParts::HullPainted; ++K)
		{
			UMaterialInstanceDynamic* Shade = UMaterialInstanceDynamic::Create(HullInks[K]->Parent.Get(), this);
			Shade->CopyParameterOverrides(HullInks[K].Get());
			Shade->SetScalarParameterValue(TEXT("HullTone"), Look.Tone * AirHullOwn::ToneOf[T]);
			HullTones.Add(Shade);
		}
	}
	FString Why;
	const AirHull::FPackRef Pack = AirHull::Read(Why);
	const AirHullPack::Group* Body = Pack.IsValid() ? Pack->Hull.Find("body") : nullptr;
	if (!Body)
	{
		return false;
	}
	// (her guns apart only where they turn: one mesh the fewer to draw for each that does not)
	const bool bGunsTurn = State->GunsTurnOn == 1;
	TArray<TArray<const AirHullPack::Group*>> Parts;
	Parts.AddDefaulted_GetRef().Add(Body);
	HullNames.Add(TEXT("body"));
	for (const AirHullPack::Group& Each : Pack->Hull.Groups)
	{
		const FString Name = UTF8_TO_TCHAR(Each.Name.c_str());
		if (&Each == Body)
		{
			continue;
		}
		if (bGunsTurn || Name.StartsWith(TEXT("bay.")))
		{
			Parts.AddDefaulted_GetRef().Add(&Each);
			HullNames.Add(Name);
		}
		else
		{
			Parts[0].Add(&Each);
		}
	}
	const AirHull::FFrame Frame{ FVector::ZeroVector, UnitsPerMetre };
	const TArray<UMaterialInterface*> Inks = { HullInks[AirParts::HullSkin].Get(), HullInks[AirParts::HullSkin + 1].Get(), HullInks[AirParts::HullGlass].Get() };
	for (const TArray<const AirHullPack::Group*>& Part : Parts)
	{
		UStaticMesh* Made = AirHull::MeshOf(this, Part, Frame, Inks);
		if (!Made)
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: new B-17: her part %s could not be made, so close to she is drawn by her model file's plain shape."), *HullNames[HullMeshes.Num()]);
			HullMeshes.Reset();
			HullNames.Reset();
			return false;
		}
		HullMeshes.Add(Made);
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: new B-17: her %d meshes made in %.0f ms (her guns %s)."), HullMeshes.Num(), 1000.0 * (FPlatformTime::Seconds() - Began),
		bGunsTurn ? TEXT("each apart, to turn") : TEXT("with her body"));
	return true;
}

bool AAirBattle::HullTriangle(const AirShow::PlaneOut& P) const
{
	if (!State || State->B17NewOn != 1 || P.bFighter)
	{
		return false;
	}
	const auto Flown = State->Show.Groups().find(P.Group);
	return Flown != State->Show.Groups().end() && AirHullOwn::OnTriangle(Flown->second.Name);
}

void AAirBattle::HullPaint(const FString& Shape)
{
	if (!State || State->B17NewOn != 1 || HullLayings.Contains(Shape))
	{
		return;
	}
	const AirParts::FShape* Near = AirParts::HullShapeOf(Shape);
	FString Why;
	const AirHull::FPackRef Pack = AirHull::Read(Why);
	if (!Near || !Pack.IsValid())
	{
		return;
	}
	// (the miniatures lay her markings after her file's own points, and an earned colour's new corners come after those:
	// UnitColoursLay's Earned, 1 where the colour is a group's)
	const int32 Own = static_cast<int32>(Pack->Hull.NearPoints);
	const bool bEarned = Near->Earned.Num() == Near->Points.Num();
	const auto Code = [Near, bEarned](int32 I) { return bEarned ? Near->Earned[I] : static_cast<uint8>(0); };
	AirHull::FPaint Earned, Marks;
	for (int32 T = 0; T + 2 < Near->Triangles.Num(); T += 3)
	{
		const int32 Corners[3] = { Near->Triangles[T], Near->Triangles[T + 1], Near->Triangles[T + 2] };
		const uint8 Codes[3] = { Code(Corners[0]), Code(Corners[1]), Code(Corners[2]) };
		const bool bMark = Corners[0] >= Own && Corners[1] >= Own && Corners[2] >= Own && Codes[0] == 0 && Codes[1] == 0 && Codes[2] == 0;
		if (!bMark && !(Codes[0] == 1 && Codes[1] == 1 && Codes[2] == 1))
		{
			continue;
		}
		// (a marking's slabs are left their undersides and rims by the way each triangle faces, as FMiniatureMesh::Face
		// winds it: a curved one's corners all carry the way out)
		const FVector& C = Near->Points[Corners[2]];
		const FVector Facing = FVector::CrossProduct(Near->Points[Corners[1]] - C, Near->Points[Corners[0]] - C).GetSafeNormal();
		if (bMark && Facing.IsNearlyZero())
		{
			continue;
		}
		AirHull::FPaint& Into = bMark ? Marks : Earned;
		for (const int32 Corner : Corners)
		{
			Into.Points.Add(Near->Points[Corner]);
			Into.Facings.Add(bMark ? Facing : Near->Normals[Corner]);
			Into.Colours.Add(Near->Colors[Corner]);
		}
	}
	HullLayings.Add(Shape, AirHull::Lay(Pack, AirHull::FFrame{ Near->Middle, UnitsPerMetre }, MoveTemp(Earned), MoveTemp(Marks)));
}

void AAirBattle::HullTick()
{
	if (!State || State->B17NewOn != 1 || HullLayings.Num() == 0)
	{
		return;
	}
	for (TPair<FString, TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>>& Pair : HullLayings)
	{
		AirHull::FLaying& Laying = *Pair.Value;
		if (Laying.bMade || !Laying.Done.IsReady() || !HullReady())
		{
			continue;
		}
		// (one a frame: a battle's looks are a handful, laid as its aircraft are first made)
		Laying.bMade = true;
		const double Began = FPlatformTime::Seconds();
		const TArray<UMaterialInterface*> Inks = { HullInks[AirParts::HullPainted].Get(), HullInks[AirParts::HullPainted + 1].Get() };
		if (UStaticMesh* Made = AirHull::InkMeshOf(this, Laying.Filled.Get(), Inks, HullMeshes[0].Get()))
		{
			HullInkMeshes.Add(Made);
			Laying.Mesh = Made;
		}
		UE_LOG(LogTheater, Display, TEXT("Air battle: new B-17: the paint of %s laid on her skin: %d triangles close to and %d from %.0f m, %.0f ms on a thread, its mesh %.0f ms."), *Pair.Key,
			static_cast<int32>(Laying.Ink.Triangles()), static_cast<int32>(Laying.Far.Triangles()), AirHull::LevelFromM[1], Laying.Ms, 1000.0 * (FPlatformTime::Seconds() - Began));
		Laying.Ink = AirHullPack::Ink();
		Laying.Far = AirHullPack::Ink();
		Laying.Filled.Reset();
		return;
	}
	// (what each bomber wears of her own: a box coming near makes two dozen, so one every HullOwnEvery frames and no more)
	if (GFrameCounter < HullOwnFrom)
	{
		return;
	}
	for (TPair<int32, TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>>& Pair : HullOwns)
	{
		AirHull::FLaying& Laying = *Pair.Value;
		if (Laying.bMade || !Laying.Done.IsReady() || !HullReady())
		{
			continue;
		}
		Laying.bMade = true;
		const double Began = FPlatformTime::Seconds();
		const TArray<UMaterialInterface*> Inks = { HullInks[AirParts::HullPainted].Get(), HullInks[AirParts::HullPainted + 1].Get() };
		if (UStaticMesh* Made = AirHull::InkMeshOf(this, Laying.Filled.Get(), Inks, HullMeshes[0].Get()))
		{
			HullInkMeshes.Add(Made);
			Laying.Mesh = Made;
		}
		// (said of the first and of one that took long; of the rest only to one who asks)
		const double Took = 1000.0 * (FPlatformTime::Seconds() - Began);
		const FString Said = FString::Printf(TEXT("Air battle: new B-17: what bomber %d wears of her own: %d triangles close to and %d from %.0f m, %.0f ms on a thread, its mesh %.1f ms."), Pair.Key,
			static_cast<int32>(Laying.Ink.Triangles()), static_cast<int32>(Laying.Far.Triangles()), AirHull::LevelFromM[1], Laying.Ms, Took);
		if (HullOwnFrom == 0 || Took > 8.0)
		{
			UE_LOG(LogTheater, Display, TEXT("%s"), *Said);
		}
		else
		{
			UE_LOG(LogTheater, Verbose, TEXT("%s"), *Said);
		}
		HullOwnFrom = GFrameCounter + AirParts::HullOwnEvery;
		Laying.Ink = AirHullPack::Ink();
		Laying.Far = AirHullPack::Ink();
		Laying.Filled.Reset();
		return;
	}
}

bool AAirBattle::HullHang(int32 Key, UProceduralMeshComponent* Mesh, FPlaneMade& Made)
{
	const AirParts::FShape* Near = State && State->B17NewOn == 1 ? AirParts::HullShapeOf(Made.Shape) : nullptr;
	if (!Near || !Mesh || !HullReady())
	{
		return false;
	}
	const int32 Tone = AirHullOwn::ToneFor(Key); // (0: her sheets as they are painted)
	for (UStaticMesh* Each : HullMeshes)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("AirHull_%d"), Key)));
		Part->SetupAttachment(Mesh);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(Made.bShadow);
		Part->LightingChannels.bChannel1 = true;
		Part->SetTranslucentSortPriority(ScrewSort()); // (her glass, among the see-through things as her airscrews are)
		Part->SetStaticMesh(Each);
		if (HullTones.IsValidIndex(Tone * AirParts::HullPainted - 1))
		{
			for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
			{
				for (int32 K = 0; K < AirParts::HullPainted; ++K)
				{
					if (Part->GetMaterial(Slot) == HullInks[K])
					{
						Part->SetMaterial(Slot, HullTones[(Tone - 1) * AirParts::HullPainted + K].Get());
						break;
					}
				}
			}
		}
		// (her meshes about her file's own origin, her shape about its middle)
		Part->SetRelativeLocation(-Near->Middle);
		Part->RegisterComponent();
		Made.HullParts.Add(Part);
	}
	return true;
}

void AAirBattle::HullTurn(FPlaneMade& Made, const FString& Part, const FVector& Middle, const FVector& Pivot, const FQuat& Turn)
{
	const int32 K = HullNames.IndexOfByKey(Part);
	if (Made.HullParts.IsValidIndex(K) && Made.HullParts[K].IsValid())
	{
		Made.HullParts[K]->SetRelativeLocationAndRotation(Pivot + Turn.RotateVector(-Middle - Pivot), Turn);
	}
}

UStaticMeshComponent* AAirBattle::HullOver(const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>& Laying, UProceduralMeshComponent* Mesh, const FVector& Middle)
{
	UStaticMesh* Laid = Laying.IsValid() && Laying->bMade ? Laying->Mesh.Get() : nullptr;
	if (!Laid)
	{
		return nullptr;
	}
	UStaticMeshComponent* Ink = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), TEXT("AirHullInk")));
	Ink->SetupAttachment(Mesh);
	Ink->SetMobility(EComponentMobility::Movable);
	Ink->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ink->SetCastShadow(false);
	Ink->LightingChannels.bChannel1 = true;
	Ink->SetStaticMesh(Laid);
	Ink->SetRelativeLocation(-Middle);
	Ink->RegisterComponent();
	return Ink;
}

void AAirBattle::HullFly(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::PlaneOut& P)
{
	const AirParts::FShape* Near = Made.bHull ? AirParts::HullShapeOf(Made.Shape) : nullptr;
	if (!Near)
	{
		return;
	}
	// (the paint over her, once it is laid)
	if (!Made.HullInk.IsValid())
	{
		const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>* Laying = HullLayings.Find(Made.Shape);
		Made.HullInk = Laying ? HullOver(*Laying, Mesh, Near->Middle) : nullptr;
	}
	// (and what no other of the raid wears: her group's keys run on from its first, so its squadrons and its letters do too)
	if (!Made.HullOwnInk.IsValid())
	{
		TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>& Own = HullOwns.FindOrAdd(P.Key);
		if (!Own.IsValid())
		{
			FString Why;
			const AirHull::FPackRef Pack = AirHull::Read(Why);
			if (Pack.IsValid())
			{
				const auto Flown = State->Show.Groups().find(P.Group); // (one named for a group of the war wears its marks)
				Own = AirHull::LayOwn(Pack, AirHullOwn::Of(P.Group, P.Key - FMath::Max(0, State->Show.FirstKey(P.Group)), Flown != State->Show.Groups().end() ? Flown->second.Name : std::string()), Near->Earned.Num() == Near->Points.Num() ? 1 : 0, UnitsPerMetre);
			}
		}
		Made.HullOwnInk = HullOver(Own, Mesh, Near->Middle);
	}
	HullShow(Made, true);
	// Her bay doors as the flight core has them, turned only when they have moved: each of her file's doors by the part of
	// hers that hangs at its hinge.
	if (Made.bBay && Near->Doors.Num() == 2 && FMath::Abs(P.Bay - Made.BayShown) > 0.004)
	{
		FString Why;
		const AirHull::FPackRef Pack = AirHull::Read(Why);
		const AirHull::FFrame Frame{ Near->Middle, UnitsPerMetre };
		for (const AirParts::FShape::FPiece& Door : Near->Doors)
		{
			FString Part;
			double Nearest = TNumericLimits<double>::Max();
			for (const FString& Name : HullNames)
			{
				const AirHullPack::Group* Group = Pack.IsValid() && Name.StartsWith(TEXT("bay.")) ? Pack->Hull.Find(TCHAR_TO_UTF8(*Name)) : nullptr;
				const double Off = Group ? FVector::Dist(Frame.Place({ Group->Pivot[0], Group->Pivot[1], Group->Pivot[2] }), Door.Pivot) : Nearest;
				if (Off < Nearest)
				{
					Nearest = Off;
					Part = Name;
				}
			}
			HullTurn(Made, Part, Near->Middle, Door.Pivot, FQuat(Door.Axis, FMath::DegreesToRadians(FMath::Clamp(P.Bay, 0.0, 1.0) * FMath::Min(80.0, Door.Most))));
		}
		Made.BayShown = P.Bay;
	}
}

void AAirBattle::HullShow(FPlaneMade& Made, bool bShow)
{
	if (!Made.bHull)
	{
		return;
	}
	for (const TWeakObjectPtr<UStaticMeshComponent>& Part : Made.HullParts)
	{
		if (!Part.IsValid())
		{
			continue;
		}
		if (Part->IsVisible() != bShow)
		{
			Part->SetVisibility(bShow);
		}
		if (bShow && Part->CastShadow != Made.bShadow)
		{
			Part->SetCastShadow(Made.bShadow);
		}
	}
	for (const TWeakObjectPtr<UStaticMeshComponent>& Ink : { Made.HullInk, Made.HullOwnInk })
	{
		if (Ink.IsValid() && Ink->IsVisible() != bShow)
		{
			Ink->SetVisibility(bShow);
		}
	}
}

void AAirBattle::HullSort(FPlaneMade& Made, int32 Order)
{
	for (const TWeakObjectPtr<UStaticMeshComponent>& Part : Made.HullParts)
	{
		if (Part.IsValid())
		{
			Part->SetTranslucentSortPriority(Order);
		}
	}
}

void AAirBattle::HullDrop(FPlaneMade& Made)
{
	for (const TWeakObjectPtr<UStaticMeshComponent>& Part : Made.HullParts)
	{
		if (Part.IsValid())
		{
			Part->DestroyComponent();
		}
	}
	Made.HullParts.Reset();
	for (TWeakObjectPtr<UStaticMeshComponent>* Ink : { &Made.HullInk, &Made.HullOwnInk })
	{
		if (Ink->IsValid())
		{
			(*Ink)->DestroyComponent();
		}
		Ink->Reset();
	}
	Made.bHull = false;
}

bool AAirBattle::HullStrikes(FPlaneMade& Made, const TArray<int32>& Loose)
{
	const AirParts::FShape* Near = Made.bHull ? AirParts::HullShapeOf(Made.Shape) : nullptr;
	FString Why;
	const AirHull::FPackRef Pack = AirHull::Read(Why);
	if (!Near || Near->Colors.Num() != Near->Points.Num() || Near->Normals.Num() != Near->Points.Num() || !Pack.IsValid() || Pack->Skin.Count() == 0)
	{
		return false;
	}
	const AirHull::FFrame Frame{ Near->Middle, UnitsPerMetre };
	for (const int32 K : Loose)
	{
		FPlaneMade::FMark& Mark = Made.Marks[K];
		AirHullPack::Skin::Place Here;
		bool bOn = false;
		for (const double Reach : { 0.25, 0.8, 2.5, 8.0 })
		{
			bOn = bOn || Pack->Skin.On(Frame.PlaceBack(Mark.At), {}, Reach, Here);
		}
		FVector On = bOn ? Frame.Place(Here.At) : Mark.At;
		// (her paint there, for its soot: the nearest point of her file's shape, which her stars and a group's colours are
		// on; and the place itself, for one struck nowhere near her skin)
		double Best = TNumericLimits<double>::Max();
		int32 Point = 0;
		for (int32 I = 0; I < Near->Points.Num(); ++I)
		{
			const double D = FVector::DistSquared(Near->Points[I], On);
			if (D < Best)
			{
				Best = D;
				Point = I;
			}
		}
		Mark.Skin = Near->Colors[Point];
		if (!bOn)
		{
			On = Near->Points[Point];
		}
		Mark.Out = bOn ? Frame.Way(Here.Out) : Near->Normals[Point];
		Mark.At = On + Mark.Out * (AirParts::HullStrikeLiftM * UnitsPerMetre);
		Mark.bOnSkin = true;
	}
	return true;
}

void AAirBattle::HullLightSet(double UnderScale)
{
	// What her glass mirrors and the sun's glint in it, GlassLightSet's sums on her own ink: her panes are see-through with
	// the row flyGlass off too.
	if (!State.IsValid() || State->B17NewOn != 1 || HullInks.Num() != AirParts::HullInksAll)
	{
		return;
	}
	const bool bNight = State->Board.bNight;
	const bool bOverLand = State->Board.StageKey.empty() && !State->Board.Land.empty();
	AirSheen::Rgb Above, Under;
	AirSheen::FillOf(7.0, WeatherSky, UnderScale * AirSheen::UnderOf(WeatherBounce, bNight), WeatherBounce, bNight, bOverLand, AirSheen::FillTune(), Above, Under);
	const FLinearColor SkyNow(static_cast<float>(Above.R), static_cast<float>(Above.G), static_cast<float>(Above.B), 0.0f);
	const FLinearColor BelowNow(static_cast<float>(Under.R), static_cast<float>(Under.G), static_cast<float>(Under.B), 0.0f);
	const FVector Sun = TowardSun().GetSafeNormal();
	const double Glint = AirGlass::Tune().Glint * AirGlass::GlintLight * FMath::Clamp(static_cast<double>(WeatherSun), 0.0, 1.0);
	const FLinearColor SunNow(static_cast<float>(Sun.X), static_cast<float>(Sun.Y), static_cast<float>(Sun.Z), bNight ? 0.0f : static_cast<float>(Glint));
	if (SkyNow.Equals(HullSkyWas, 0.002f) && BelowNow.Equals(HullBelowWas, 0.002f) && SunNow.Equals(HullSunWas, 0.002f))
	{
		return;
	}
	HullSkyWas = SkyNow;
	HullBelowWas = BelowNow;
	HullSunWas = SunNow;
	UMaterialInstanceDynamic* Pane = HullInks[AirParts::HullGlass];
	Pane->SetVectorParameterValue(TEXT("GlassSky"), SkyNow);
	Pane->SetVectorParameterValue(TEXT("GlassBelow"), BelowNow);
	Pane->SetVectorParameterValue(TEXT("GlassSun"), SunNow);
}
