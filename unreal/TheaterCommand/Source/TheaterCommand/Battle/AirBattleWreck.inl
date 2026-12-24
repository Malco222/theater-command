// What falls off an aircraft that breaks up, drawn as the aircraft's own wing, tail, fuselage and torn skin (the row
// "flyRealWreck", AIR-SCENE.md item 128; the Mac's own picture of Bremen, 23 December 2026: a flat grey-green board under a
// burning wing). Included by AirBattle.cpp alone, after AirBattleHull.inl, whose way of letting a piece leave her this follows.
//
// A piece the flight core throws (AirShow::Thing) was one flat box laid afresh each frame. Now Battle/AirWreck cuts it from the
// shape its aircraft was drawn by, on the pool's threads, and it hangs on a mesh of its own that is only moved from then on. A
// piece is not drawn until it is cut, a few frames inside the burst that threw it. Every aircraft that breaks up the same way
// shares one cut, and its scraps are four of each kind. An aircraft that lost a wing or her tail and still falls (PlaneOut::Gone)
// is drawn as what is left of her, cut at the same line. One that wears painted sheets (AirBattleSkins.inl; AIR-SCENE.md item
// 133) is cut out of the mesh that wears them, her stars with it, and drawn in her own inks: a wing falls in the paint it flew
// in, and with the airscrews of its engines, standing still. The new B-17 has breaks of her own (HullPiece): with "flyTornOff" on
// only her scraps are these. Off, the boxes, and nothing here does anything.

#pragma once

#include "Battle/AirWreck.h"
#include "Misc/ScopeLock.h"

#include <atomic>

/** One cut: her part or scrap, made on a thread, in the engine's units about its own weight. One in plain paint is all in the
 * first of its sections; of one that wears sheets each is an ink's (AirWreck::Ink). */
struct AAirBattle::FWreckCut
{
	struct FSection
	{
		TArray<FVector> Points, Normals;
		TArray<int32> Triangles;
		TArray<FColor> Colours;
		TArray<FVector2D> Sheet;
		TArray<FProcMeshTangent> Along;
	};
	FSection Of[AirWreck::InksAll];
	/** Where its weight is in her shape's frame. */
	FVector Heart = FVector::ZeroVector;
	int32 Points = 0, Faces = 0;
	double Ms = 0.0;
	std::atomic<bool> bDone{ false };
	uint64 Asked = 0;
};

/** What she is cut from, in metres, X ahead and Y to starboard, and her airscrews standing still. Of one that wears sheets her
 * pack and what is laid on it, which the first thread to cut her reads into Mesh. */
struct AAirBattle::FWreckWhole
{
	AirWreck::Mesh Mesh;
	std::vector<AirWreck::Screw> Screws;
	AirHull::FPackRef Pack;
	TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe> Laid;
	int32 Level = 0;
	AirWreck::Vec Middle;
	/** How far she reaches to one side on the slant, for M_AirHull's sway (AirHullOwn::Across). */
	double Half = 24.0;
	FCriticalSection Reading;
	bool bRead = false;

	void Read()
	{
		FScopeLock Lock(&Reading);
		if (bRead)
		{
			return;
		}
		bRead = true;
		if (Pack.IsValid())
		{
			AirWreck::TakeHull(Mesh, Pack->Hull, Level, Middle);
			if (Laid.IsValid())
			{
				AirWreck::TakeInk(Mesh, Level == 0 ? Laid->Ink : Laid->Far, Level, Middle);
			}
		}
	}
};

void AAirBattle::WreckRead()
{
	for (TPair<int32, FWreckPiece>& Piece : WreckPieces)
	{
		if (Piece.Value.Mesh.IsValid())
		{
			Piece.Value.Mesh->DestroyComponent();
		}
	}
	WreckPieces.Reset();
	WreckCuts.Reset();
	WreckFrom.Reset();
	WreckSaid = 0;
	if (!State)
	{
		return;
	}
	State->RealWreckOn = FLandLive::RuleNow(TEXT("flyRealWreck")) ? 1 : 0;
	if (State->RealWreckOn == 1)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: wreckage cut from the aircraft: on (the Battle rules card's Wreckage cut from the aircraft; -TheaterAirNoRealWreck for the plain boards)."));
	}
}

void AAirBattle::WreckPaint(FWreckPiece& Piece, const FPlaneMade& Made, int32 Key, double Away) const
{
	// (only one that has been drawn close to in her sheets, and falls that near: past it her far shape's paint is what was seen)
	if (!Piece.bNear || !Made.bHull)
	{
		return;
	}
	const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>* Laid = nullptr;
	if (Made.Skin.IsValid())
	{
		const int32 From = AirGrit::OwnOf(Key, State->PlaneGritOn == 1 ? State->PlaneGritOwns : AirGrit::OwnMany) * AirParts::HullGlass;
		for (int32 K = 0; K < AirWreck::InksAll && Made.Skin->Worn.IsValidIndex(From + K); ++K)
		{
			Piece.Inks.Add(Made.Skin->Worn[From + K]);
		}
		Laid = SkinLayings.Find(AirParts::Wide(AirHullKinds::LaidKey(AirParts::Narrow(Made.Shape))));
	}
	else
	{
		const int32 From = AirHullOwn::DirtFor(Key) * AirParts::HullGlass;
		for (int32 K = 0; K < AirWreck::InksAll && HullDirts.IsValidIndex(From + K); ++K)
		{
			Piece.Inks.Add(HullDirts[From + K].Get());
		}
		Laid = HullLayings.Find(Made.Shape);
	}
	if (Piece.Inks.Num() != AirWreck::InksAll)
	{
		Piece.Inks.Reset(); // (in her file's paint, as one that wears no sheets)
		return;
	}
	Piece.Pack = HullPackOf(Made);
	// (her stars once they are laid; one shot down before that falls without them)
	if (Laid && (*Laid)->bMade)
	{
		Piece.Laid = *Laid;
	}
	// (and her own number, on a part of her that has a side for it: item 138)
	if (const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe> Own = SkinOwnOf(Made, Key); Own.IsValid() && Own->bMade && (Piece.Mask & (AirWreck::Body | AirWreck::Tail)) != 0)
	{
		Piece.Own = Own;
		Piece.Of = Key;
	}
	// (the new B-17 at her finest is a quarter of a million triangles: never cut out of that)
	Piece.Level = Made.Skin.IsValid() && Away < AirHull::LevelFromM[1] ? 0 : 1;
}

AAirBattle::FWreckCut* AAirBattle::WreckCutOf(const FWreckPiece& Piece)
{
	// (a wing parts at one of three places: near enough the same place is the same cut)
	const int32 At = FMath::RoundToInt32(Piece.Share * 100.0), Mask = Piece.Mask, Kind = Piece.Kind, Variant = Piece.Variant;
	const FString Source = Piece.Pack.IsValid() ? FString::Printf(TEXT("%s|sheets %d%s"), *Piece.Shape, Piece.Level, Piece.Laid.IsValid() ? TEXT("") : TEXT(" bare")) : Piece.Shape;
	// (what falls takes the airscrews of its engines along; those on what is left of her turn as discs of their own, WreckRest)
	FString Key = Mask != 0 ? FString::Printf(TEXT("%s|%s%d at %d"), *Source, Piece.bRest ? TEXT("rest") : TEXT("part"), Mask, At) : FString::Printf(TEXT("%s|scrap%d %d"), *Source, Kind, Variant);
	if (Piece.Own.IsValid())
	{
		Key += FString::Printf(TEXT("|of %d"), Piece.Of); // (with a number of her own on it, no other's)
	}
	if (const TSharedPtr<FWreckCut, ESPMode::ThreadSafe>* Have = WreckCuts.Find(Key))
	{
		(*Have)->Asked = WreckFrame;
		return Have->Get();
	}
	const AirParts::FShape* From = AirParts::Shapes().Find(Piece.Shape);
	if (!From || From->Points.Num() == 0 || From->Colors.Num() != From->Points.Num() || From->Normals.Num() != From->Points.Num())
	{
		return nullptr;
	}
	// (her shape once for all the pieces asked of it together)
	TSharedPtr<FWreckWhole, ESPMode::ThreadSafe>& Whole = WreckFrom.FindOrAdd(Source);
	if (!Whole.IsValid())
	{
		Whole = MakeShared<FWreckWhole, ESPMode::ThreadSafe>();
		const auto Take = [this](AirWreck::Mesh& Into, const FVector& Off, const TArray<FVector>& Points, const TArray<FVector>& Normals, const TArray<FColor>& Colours, const TArray<int32>& Triangles)
		{
			if (Normals.Num() != Points.Num() || Colours.Num() != Points.Num())
			{
				return;
			}
			const int32 First = static_cast<int32>(Into.Count());
			for (int32 K = 0; K < Points.Num(); ++K)
			{
				const FVector P = (Points[K] + Off) / UnitsPerMetre;
				Into.Points.insert(Into.Points.end(), { static_cast<float>(-P.X), static_cast<float>(-P.Y), static_cast<float>(P.Z) });
				Into.Normals.insert(Into.Normals.end(), { static_cast<float>(-Normals[K].X), static_cast<float>(-Normals[K].Y), static_cast<float>(Normals[K].Z) });
				Into.Colours.insert(Into.Colours.end(), { Colours[K].R, Colours[K].G, Colours[K].B });
			}
			for (const int32 Corner : Triangles)
			{
				Into.Triangles.push_back(First + Corner);
			}
		};
		if (Piece.Pack.IsValid())
		{
			// (in her pack's own metres, about her shape's middle)
			const AirHullPack::Group* Body = Piece.Pack->Hull.Find("body");
			Whole->Pack = Piece.Pack;
			Whole->Laid = Piece.Laid;
			Whole->Level = Piece.Level;
			Whole->Middle = AirWreck::Vec{ -From->Middle.X / UnitsPerMetre, -From->Middle.Y / UnitsPerMetre, From->Middle.Z / UnitsPerMetre };
			Whole->Half = Body && !From->Skin.IsEmpty() ? AirHullKinds::HalfOf(Body->Low, Body->High) : Whole->Half;
		}
		else
		{
			Take(Whole->Mesh, FVector::ZeroVector, From->Points, From->Normals, From->Colors, From->Triangles);
			// (what her near shape has as pieces of their own: her bay's doors and her turrets and guns. Her panes are blown out.)
			for (const AirParts::FShape::FPiece& Door : From->Doors)
			{
				Take(Whole->Mesh, FVector::ZeroVector, Door.Points, Door.Normals, Door.Colors, Door.Triangles);
			}
			for (const AirParts::FShape::FPiece& Gun : From->Guns)
			{
				Take(Whole->Mesh, FVector::ZeroVector, Gun.Points, Gun.Normals, Gun.Colors, Gun.Triangles);
			}
		}
		for (int32 K = 0; Piece.bNear && K < From->Screws.Num(); ++K)
		{
			TArray<FVector> Points, Normals;
			TArray<int32> Triangles;
			TArray<FColor> Colours;
			AirParts::StoppedScrew(From->Screws[K], PropFilmOn(), Points, Triangles, Normals, Colours);
			// (each stopped where it happened to)
			const FQuat Stopped = FRotator(0.0, 0.0, 23.0 + 47.0 * K).Quaternion();
			for (int32 I = 0; I < Points.Num(); ++I)
			{
				Points[I] = Stopped.RotateVector(Points[I]);
				Normals[I] = Stopped.RotateVector(Normals[I]);
			}
			const FVector Hub = From->Screws[K].Hub;
			AirWreck::Screw& Still = Whole->Screws.emplace_back();
			Still.Hub = AirWreck::Vec{ -Hub.X / UnitsPerMetre, -Hub.Y / UnitsPerMetre, Hub.Z / UnitsPerMetre };
			Take(Still.Blades, Hub, Points, Normals, Colours, Triangles);
		}
	}
	const TSharedPtr<FWreckCut, ESPMode::ThreadSafe> Cut = MakeShared<FWreckCut, ESPMode::ThreadSafe>();
	Cut->Asked = WreckFrame;
	WreckCuts.Add(Key, Cut);
	Async(EAsyncExecution::ThreadPool, [Cut, Whole, Mask, Kind, Variant, bRest = Piece.bRest, Own = Piece.Own, PartsAt = At * 0.01, Units = UnitsPerMetre]()
	{
		const double Began = FPlatformTime::Seconds();
		Whole->Read();
		AirWreck::Mesh Numbered;
		if (Own.IsValid())
		{
			Numbered = Whole->Mesh;
			AirWreck::TakeInk(Numbered, Whole->Level == 0 ? Own->Ink : Own->Far, Whole->Level, Whole->Middle);
		}
		const AirWreck::Mesh& Of = Own.IsValid() ? Numbered : Whole->Mesh;
		AirWreck::Vec Heart;
		const AirWreck::Mesh Made = Mask == 0 ? AirWreck::CutScrap(Of, Kind, Variant, Heart)
			: bRest ? AirWreck::CutPart(Of, Mask, PartsAt, Heart) : AirWreck::CutPart(Of, Mask, PartsAt, Heart, Whole->Screws);
		Cut->Heart = FVector(-Heart.X, -Heart.Y, Heart.Z) * Units;
		Cut->Points = static_cast<int32>(Made.Count());
		Cut->Faces = static_cast<int32>(Made.Triangles.size() / 3);
		const auto Lay = [&Cut, &Whole, Units](const AirWreck::Mesh& Each, int32 Ink)
		{
			FWreckCut::FSection& Into = Cut->Of[Ink];
			const int32 Many = static_cast<int32>(Each.Count());
			const bool bSheets = Each.Painted();
			Into.Points.Reserve(Many);
			Into.Normals.Reserve(Many);
			Into.Colours.Reserve(Many);
			Into.Sheet.Reserve(bSheets ? Many : 0);
			Into.Along.Reserve(bSheets ? Many : 0);
			for (size_t I = 0; I < static_cast<size_t>(Many); ++I)
			{
				const size_t K = I * 3;
				Into.Points.Add(FVector(-Each.Points[K], -Each.Points[K + 1], Each.Points[K + 2]) * Units - Cut->Heart);
				Into.Normals.Add(FVector(-Each.Normals[K], -Each.Normals[K + 1], Each.Normals[K + 2]));
				// (on her painted sheets the alpha is her place across, by her file's own metres, for M_AirHull's sway)
				Into.Colours.Add(FColor(Each.Colours[K], Each.Colours[K + 1], Each.Colours[K + 2],
					bSheets && Ink < AirWreck::LaidA ? AirHullOwn::Across(Each.Points[K] + Whole->Middle.X, Each.Points[K + 1] + Whole->Middle.Y, Whole->Half) : 255));
				if (bSheets)
				{
					Into.Sheet.Add(FVector2D(Each.Sheet[I * 2], Each.Sheet[I * 2 + 1]));
					Into.Along.Add(FProcMeshTangent(FVector(-Each.Along[I * 4], -Each.Along[I * 4 + 1], Each.Along[I * 4 + 2]), Each.Along[I * 4 + 3] < 0.0f));
				}
			}
			Into.Triangles.Append(Each.Triangles.data(), static_cast<int32>(Each.Triangles.size()));
		};
		if (Made.Painted())
		{
			const std::vector<AirWreck::Mesh> Inks = AirWreck::ByInk(Made);
			for (int32 Ink = 0; Ink < AirWreck::InksAll; ++Ink)
			{
				Lay(Inks[static_cast<size_t>(Ink)], Ink);
			}
		}
		else
		{
			Lay(Made, 0);
		}
		Cut->Ms = 1000.0 * (FPlatformTime::Seconds() - Began);
		Cut->bDone.store(true, std::memory_order_release);
	});
	return Cut.Get();
}

UProceduralMeshComponent* AAirBattle::WreckMeshOf(FWreckPiece& Piece, USceneComponent* On, bool bShadow)
{
	// (as many a frame as two milliseconds hold: a piece waits its turn unseen)
	FWreckCut* Cut = WreckCutOf(Piece);
	if (!Cut || !Cut->bDone.load(std::memory_order_acquire) || Cut->Faces == 0 || WreckMs > 2.0)
	{
		return nullptr;
	}
	const double Began = FPlatformTime::Seconds();
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, MakeUniqueObjectName(this, UProceduralMeshComponent::StaticClass(), TEXT("AirWreck")));
	Mesh->SetupAttachment(On ? On : GetRootComponent());
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(bShadow);
	Mesh->LightingChannels.bChannel1 = true;
	Mesh->bUseAsyncCooking = false;
	if (!On)
	{
		Mesh->SetUsingAbsoluteLocation(true);
		Mesh->SetUsingAbsoluteRotation(true);
		Mesh->SetUsingAbsoluteScale(true);
	}
	Mesh->RegisterComponent();
	int32 Section = 0;
	for (int32 Ink = 0; Ink < AirWreck::InksAll; ++Ink)
	{
		const FWreckCut::FSection& From = Cut->Of[Ink];
		if (From.Triangles.Num() == 0)
		{
			continue;
		}
		UMaterialInterface* const Worn = Piece.Inks.IsValidIndex(Ink) ? Piece.Inks[Ink].Get() : nullptr;
		Mesh->CreateMeshSection(Section, From.Points, From.Triangles, From.Normals, From.Sheet, From.Colours, From.Along, false);
		Mesh->SetMaterial(Section, Worn ? Worn : SkinInk());
		++Section;
	}
	Piece.Mesh = Mesh;
	Piece.Heart = Cut->Heart;
	WreckMs += 1000.0 * (FPlatformTime::Seconds() - Began);
	if (WreckSaid < 12)
	{
		++WreckSaid;
		UE_LOG(LogTheater, Display, TEXT("Air battle: wreckage cut from the aircraft: %s, %s: %d triangles in %s, %.0f ms on a thread, its mesh %.1f ms."), *Piece.Shape,
			Piece.Mask != 0 ? *FString::Printf(TEXT("parts %d"), Piece.Mask) : *FString::Printf(TEXT("scrap %d.%d"), Piece.Kind, Piece.Variant),
			Cut->Faces, Piece.Pack.IsValid() ? Piece.Laid.IsValid() ? TEXT("her painted sheets") : TEXT("her painted sheets, no markings laid yet") : TEXT("plain paint"), Cut->Ms, 1000.0 * (FPlatformTime::Seconds() - Began));
	}
	return Mesh;
}

FString AAirBattle::WreckShapeOf(const FPlaneMade& Made, double Away) const
{
	// (about where she is drawn close to herself, the shape she is drawn by there, and only so many of those at once; else
	// her far one)
	constexpr int32 MostNear = 14;
	int32 Near = 0;
	for (const TPair<int32, FWreckPiece>& Each : WreckPieces)
	{
		Near += Each.Value.bNear && Each.Value.Mask != 0 ? 1 : 0;
	}
	return Made.bTwoShapes && (Away > 350.0 || Near >= MostNear) ? Made.Shape + TEXT("|far") : Made.Shape;
}

bool AAirBattle::WreckPiece(const AirShow::Thing& T, const FVector& At, double Away)
{
	if (!State || State->RealWreckOn != 1)
	{
		return false;
	}
	const int32 Named = T.Key * 16 + T.Part;
	FWreckPiece* Piece = WreckPieces.Find(Named);
	if (!Piece)
	{
		constexpr int32 MostPieces = 72;
		const FPlaneMade* Made = PlaneMade.Find(T.Key / 8);
		if (!Made)
		{
			return false; // (nobody's: the plain box)
		}
		if (T.Part != 0 && State->TornOffOn == 1 && HullTornMeshes.Num() > 0 && AirParts::HullShapeOf(Made->Shape))
		{
			return true; // (the new B-17's, and HullPiece has let that part of her go already)
		}
		const int32 Kind = T.Part != 0 ? 0 : AirWreck::ScrapOf(T.Size / FMath::Max(1.0, Made->Span), T.Key % 8);
		// (a panel of skin a metre across is under a pixel past this; and past the most at once a piece is let go unseen)
		if (WreckPieces.Num() >= MostPieces || (T.Part == 0 && Away > (Kind == AirWreck::Panel ? 1200.0 : 3500.0)))
		{
			return true;
		}
		FWreckPiece Fresh;
		Fresh.Shape = WreckShapeOf(*Made, Away);
		Fresh.bNear = !Fresh.Shape.EndsWith(TEXT("|far"));
		Fresh.Mask = T.Part;
		Fresh.Share = T.PartAt > 0.0 ? T.PartAt : 0.2;
		Fresh.Kind = Kind;
		Fresh.Variant = static_cast<int32>(GetTypeHash(T.Key) % static_cast<uint32>(AirWreck::Variants));
		Fresh.bShadow = Made->bShadow;
		Fresh.Stood = Made->Was.GetRotation();
		Fresh.From = Made->Was;
		Fresh.Born = At;
		WreckPaint(Fresh, *Made, T.Key / 8, Away);
		Piece = &WreckPieces.Add(Named, Fresh);
	}
	Piece->Drawn = WreckFrame;
	UProceduralMeshComponent* Mesh = Piece->Mesh.Get();
	const bool bFresh = !Mesh;
	if (!Mesh)
	{
		Mesh = WreckMeshOf(*Piece, nullptr, Piece->bShadow);
		if (!Mesh)
		{
			return true;
		}
		// (a part of her goes from where it was on her; one first seen well after it parted, and a scrap, from its own place)
		Piece->Off = Piece->Mask != 0 ? Piece->From.TransformPosition(Piece->Heart) - Piece->Born : FVector::ZeroVector;
		if (Piece->Off.Size() > 25.0 * UnitsPerMetre)
		{
			Piece->Off = FVector::ZeroVector;
		}
	}
	const AirWreck::Swing Turned = AirWreck::SwingOf(Piece->Mask, T.Flutter > 0.0, T.Spin, T.Age);
	const FQuat HalfRound = FRotator(0.0, 180.0, 0.0).Quaternion();
	const FQuat Now = FQuat(FVector::UpVector, Turned.Round) * Piece->Stood * HalfRound.Inverse()
		* FRotator(FMath::RadiansToDegrees(Turned.Over), 0.0, FMath::RadiansToDegrees(Turned.Roll)).Quaternion() * HalfRound;
	Mesh->SetWorldLocationAndRotation(At + Piece->Off, Now, false, nullptr, bFresh ? ETeleportType::ResetPhysics : ETeleportType::None);
	return true;
}

bool AAirBattle::WreckHolds(const FPlaneMade& Made, const AirShow::PlaneOut& P, double Away) const
{
	return State && State->RealWreckOn == 1 && P.Gone != 0 && Away < 2500.0 && !HullTorn(Made, P);
}

bool AAirBattle::WreckRest(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::PlaneOut& P, double Away)
{
	// (what is left of her, on her own mesh's place: a key no thrown piece has)
	const int32 Named = -1 - P.Key;
	FWreckPiece* Rest = WreckPieces.Find(Named);
	const int32 Left = (AirWreck::Body | AirWreck::Starboard | AirWreck::Port | AirWreck::Tail) & ~P.Gone;
	if (!WreckHolds(Made, P, Away) || Left == 0)
	{
		return false;
	}
	if (Rest && (Rest->Mask != Left || (Rest->Mesh.IsValid() && Rest->Mesh->GetAttachParent() != Mesh)))
	{
		// (something more of her has gone, or she was made again)
		if (Rest->Mesh.IsValid())
		{
			Rest->Mesh->DestroyComponent();
		}
		WreckPieces.Remove(Named);
		Rest = nullptr;
	}
	if (!Rest)
	{
		FWreckPiece Fresh;
		Fresh.Shape = WreckShapeOf(Made, Made.bNear ? 0.0 : Away);
		Fresh.bNear = !Fresh.Shape.EndsWith(TEXT("|far"));
		Fresh.Mask = Left;
		Fresh.Share = P.GoneAt > 0.0 ? P.GoneAt : 0.2;
		Fresh.bRest = true;
		WreckPaint(Fresh, Made, P.Key, Away);
		Rest = &WreckPieces.Add(Named, Fresh);
	}
	Rest->Drawn = WreckFrame;
	if (!Rest->Mesh.IsValid())
	{
		UProceduralMeshComponent* Stump = WreckMeshOf(*Rest, Mesh, Made.bShadow);
		if (!Stump)
		{
			return false; // (whole until it is cut)
		}
		Stump->SetRelativeLocation(Rest->Heart);
		// (her whole shape put by, her strikes with it; her airscrews on what is left of her are turned below)
		PlaneNear(P.Key, Mesh, false);
		ShowDiscs(Made, false);
	}
	if (Mesh->IsVisible())
	{
		Mesh->SetVisibility(false);
	}
	if (Made.StrikeSkin.IsValid() && Made.StrikeSkin->IsVisible())
	{
		Made.StrikeSkin->SetVisibility(false);
	}
	// Her airscrews, windmilling: those on a wing that went are gone with it.
	const double Out = AirWreck::WingBreak(AirWreck::Size{ Made.Span, 0.0, 0.0 }, Rest->Share) * UnitsPerMetre;
	const double Angle = FMath::Fmod(RealT * ScrewTurns * 0.3 * 360.0 + Made.Phase, 360.0);
	for (int32 K = 0; K < Made.Discs.Num(); ++K)
	{
		UProceduralMeshComponent* Disc = Made.Discs[K].Get();
		if (!Disc)
		{
			continue;
		}
		const double Side = Disc->GetRelativeLocation().Y; // (her starboard is at -Y)
		const bool bGone = FMath::Abs(Side) > Out && (P.Gone & (Side < 0.0 ? AirShow::PartStarboard : AirShow::PartPort)) != 0;
		if (Disc->IsVisible() == bGone)
		{
			Disc->SetVisibility(!bGone);
		}
		Disc->SetRelativeRotation(FRotator(0.0, 0.0, Angle + K * 23.0));
	}
	return true;
}

void AAirBattle::WreckTick()
{
	++WreckFrame;
	WreckMs = 0.0;
	if (WreckPieces.Num() == 0 && WreckCuts.Num() == 0)
	{
		return;
	}
	for (auto Piece = WreckPieces.CreateIterator(); Piece; ++Piece)
	{
		if (Piece.Value().Drawn + 1 < WreckFrame)
		{
			if (Piece.Value().Mesh.IsValid())
			{
				Piece.Value().Mesh->DestroyComponent();
			}
			Piece.RemoveCurrent();
		}
	}
	// (her shape as the cutter reads it is let go once nothing is being cut; and of the cuts, those longest unasked, past a
	// quarter of a million points of them)
	int32 Held = 0;
	bool bCutting = false;
	for (const TPair<FString, TSharedPtr<FWreckCut, ESPMode::ThreadSafe>>& Cut : WreckCuts)
	{
		const bool bDone = Cut.Value->bDone.load(std::memory_order_acquire);
		bCutting = bCutting || !bDone;
		Held += bDone ? Cut.Value->Points : 0;
	}
	if (!bCutting)
	{
		WreckFrom.Reset();
	}
	while (Held > 250000)
	{
		FString Oldest;
		uint64 Since = WreckFrame;
		for (const TPair<FString, TSharedPtr<FWreckCut, ESPMode::ThreadSafe>>& Cut : WreckCuts)
		{
			if (Cut.Value->bDone.load(std::memory_order_acquire) && Cut.Value->Asked + 30 < Since)
			{
				Since = Cut.Value->Asked + 30;
				Oldest = Cut.Key;
			}
		}
		if (Oldest.IsEmpty())
		{
			break;
		}
		Held -= WreckCuts[Oldest]->Points;
		WreckCuts.Remove(Oldest);
	}
}
