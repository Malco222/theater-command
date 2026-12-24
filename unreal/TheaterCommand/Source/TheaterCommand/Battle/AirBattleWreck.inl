// What falls off an aircraft that breaks up, drawn as the aircraft's own wing, tail, fuselage and torn skin (the row
// "flyRealWreck", AIR-SCENE.md item 128; the Mac's own picture of Bremen, 23 December 2026: a flat grey-green board under a
// burning wing). Included by AirBattle.cpp alone, after AirBattleHull.inl, whose way of letting a piece leave her this follows.
//
// A piece the flight core throws (AirShow::Thing) was one flat box laid afresh each frame. Now Battle/AirWreck cuts it from the
// shape its aircraft was drawn by, on the pool's threads, and it hangs on a mesh of its own that is only moved from then on. A
// piece is not drawn until it is cut, a few frames inside the burst that threw it. Every aircraft that breaks up the same way
// shares one cut, and its scraps are four of each kind. An aircraft that lost a wing or her tail and still falls (PlaneOut::Gone)
// is drawn as what is left of her, cut at the same line. The new B-17 has breaks of her own (HullPiece): with "flyTornOff" on
// only her scraps are these. Off, the boxes, and nothing here does anything.

#pragma once

#include "Battle/AirWreck.h"

#include <atomic>

/** One cut: her part or scrap, made on a thread, in the engine's units about its own weight. */
struct AAirBattle::FWreckCut
{
	TArray<FVector> Points, Normals;
	TArray<int32> Triangles;
	TArray<FColor> Colours;
	/** Where its weight is in her shape's frame. */
	FVector Heart = FVector::ZeroVector;
	double Ms = 0.0;
	std::atomic<bool> bDone{ false };
	uint64 Asked = 0;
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

AAirBattle::FWreckCut* AAirBattle::WreckCutOf(const FString& Shape, int32 Mask, double Share, int32 Kind, int32 Variant)
{
	// (a wing parts at one of three places: near enough the same place is the same cut)
	const int32 At = FMath::RoundToInt32(Share * 100.0);
	const FString Key = Mask != 0 ? FString::Printf(TEXT("%s|part%d at %d"), *Shape, Mask, At) : FString::Printf(TEXT("%s|scrap%d %d"), *Shape, Kind, Variant);
	if (const TSharedPtr<FWreckCut, ESPMode::ThreadSafe>* Have = WreckCuts.Find(Key))
	{
		(*Have)->Asked = WreckFrame;
		return Have->Get();
	}
	const AirParts::FShape* From = AirParts::Shapes().Find(Shape);
	if (!From || From->Points.Num() == 0 || From->Colors.Num() != From->Points.Num() || From->Normals.Num() != From->Points.Num())
	{
		return nullptr;
	}
	// (her shape in metres, X ahead and Y to starboard: once for all the pieces asked of it together)
	TSharedPtr<AirWreck::Mesh, ESPMode::ThreadSafe>& Whole = WreckFrom.FindOrAdd(Shape);
	if (!Whole.IsValid())
	{
		Whole = MakeShared<AirWreck::Mesh, ESPMode::ThreadSafe>();
		const auto Take = [this, &Whole](const TArray<FVector>& Points, const TArray<FVector>& Normals, const TArray<FColor>& Colours, const TArray<int32>& Triangles)
		{
			if (Normals.Num() != Points.Num() || Colours.Num() != Points.Num())
			{
				return;
			}
			const int32 First = static_cast<int32>(Whole->Count());
			for (int32 K = 0; K < Points.Num(); ++K)
			{
				const FVector P = Points[K] / UnitsPerMetre;
				Whole->Points.insert(Whole->Points.end(), { static_cast<float>(-P.X), static_cast<float>(-P.Y), static_cast<float>(P.Z) });
				Whole->Normals.insert(Whole->Normals.end(), { static_cast<float>(-Normals[K].X), static_cast<float>(-Normals[K].Y), static_cast<float>(Normals[K].Z) });
				Whole->Colours.insert(Whole->Colours.end(), { Colours[K].R, Colours[K].G, Colours[K].B });
			}
			for (const int32 Corner : Triangles)
			{
				Whole->Triangles.push_back(First + Corner);
			}
		};
		Take(From->Points, From->Normals, From->Colors, From->Triangles);
		// (what her near shape has as pieces of their own: her bay's doors and her turrets and guns. Her panes are blown out.)
		for (const AirParts::FShape::FPiece& Door : From->Doors)
		{
			Take(Door.Points, Door.Normals, Door.Colors, Door.Triangles);
		}
		for (const AirParts::FShape::FPiece& Gun : From->Guns)
		{
			Take(Gun.Points, Gun.Normals, Gun.Colors, Gun.Triangles);
		}
	}
	const TSharedPtr<FWreckCut, ESPMode::ThreadSafe> Cut = MakeShared<FWreckCut, ESPMode::ThreadSafe>();
	Cut->Asked = WreckFrame;
	WreckCuts.Add(Key, Cut);
	Async(EAsyncExecution::ThreadPool, [Cut, Whole, Mask, Kind, Variant, PartsAt = At * 0.01, Units = UnitsPerMetre]()
	{
		const double Began = FPlatformTime::Seconds();
		AirWreck::Vec Heart;
		const AirWreck::Mesh Made = Mask != 0 ? AirWreck::CutPart(*Whole, Mask, PartsAt, Heart) : AirWreck::CutScrap(*Whole, Kind, Variant, Heart);
		Cut->Heart = FVector(-Heart.X, -Heart.Y, Heart.Z) * Units;
		const int32 Many = static_cast<int32>(Made.Count());
		Cut->Points.Reserve(Many);
		Cut->Normals.Reserve(Many);
		Cut->Colours.Reserve(Many);
		for (size_t K = 0; K < static_cast<size_t>(Many) * 3; K += 3)
		{
			Cut->Points.Add(FVector(-Made.Points[K], -Made.Points[K + 1], Made.Points[K + 2]) * Units - Cut->Heart);
			Cut->Normals.Add(FVector(-Made.Normals[K], -Made.Normals[K + 1], Made.Normals[K + 2]));
			Cut->Colours.Add(FColor(Made.Colours[K], Made.Colours[K + 1], Made.Colours[K + 2], 255));
		}
		Cut->Triangles.Append(Made.Triangles.data(), static_cast<int32>(Made.Triangles.size()));
		Cut->Ms = 1000.0 * (FPlatformTime::Seconds() - Began);
		Cut->bDone.store(true, std::memory_order_release);
	});
	return Cut.Get();
}

UProceduralMeshComponent* AAirBattle::WreckMeshOf(FWreckPiece& Piece, USceneComponent* On, bool bShadow)
{
	// (as many a frame as two milliseconds hold: a piece waits its turn unseen)
	FWreckCut* Cut = WreckCutOf(Piece.Shape, Piece.Mask, Piece.Share, Piece.Kind, Piece.Variant);
	if (!Cut || !Cut->bDone.load(std::memory_order_acquire) || Cut->Triangles.Num() == 0 || WreckMs > 2.0)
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
	Mesh->CreateMeshSection(0, Cut->Points, Cut->Triangles, Cut->Normals, TArray<FVector2D>(), Cut->Colours, TArray<FProcMeshTangent>(), false);
	Mesh->SetMaterial(0, SkinInk());
	Piece.Mesh = Mesh;
	Piece.Heart = Cut->Heart;
	WreckMs += 1000.0 * (FPlatformTime::Seconds() - Began);
	if (WreckSaid < 12)
	{
		++WreckSaid;
		UE_LOG(LogTheater, Display, TEXT("Air battle: wreckage cut from the aircraft: %s, %s: %d triangles, %.0f ms on a thread, its mesh %.1f ms."), *Piece.Shape,
			Piece.Mask != 0 ? *FString::Printf(TEXT("parts %d"), Piece.Mask) : *FString::Printf(TEXT("scrap %d.%d"), Piece.Kind, Piece.Variant),
			Cut->Triangles.Num() / 3, Cut->Ms, 1000.0 * (FPlatformTime::Seconds() - Began));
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
		Held += bDone ? Cut.Value->Points.Num() : 0;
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
		Held -= WreckCuts[Oldest]->Points.Num();
		WreckCuts.Remove(Oldest);
	}
}
