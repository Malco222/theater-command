// The painted aircraft past 300 m (the row "flyFarPaint", AIR-SCENE.md item 190a; Brian, 25 December 2026: "find ways to make
// the graphics in the game better but also removing waste"). Included by AirBattle.cpp alone, after AirBattleSkins.inl, whose
// types these are, the new B-17's (AirBattleHull.inl) among them.
//
// One close to is drawn by meshes of her own in painted sheets; past 300 m (AirNearest.h) she was her model file's far shape in
// flat paint. With the row on she keeps her sheets: a far skin of three levels (Content/Models/Hull/Far, Battle/AirFar.h), each
// with her stars, her type's number and her group's colours laid on it, on a thread of the painters'. They are drawn as the other
// far aircraft are, a copy each (PlaneCopies), on inks that read what is each one's own from her copy: as worn as she is close
// to, so that nothing changes at 300 m but how fine she is. Her airscrews' haze is copies of a mesh of its own.
//
// Two things her copy cannot show. A stopped airscrew's blades are drawn by her own mesh, with nothing else of her on it. The
// holes in one that has been hit are laid on the skin she wears close to, so the few that show them stay close to until 450 m.
//
// Until her paint there is laid, where anything of it is missing, and with the row off, she is drawn as before.

#pragma once

#include "Battle/AirFar.h"

namespace AirParts
{
	/** Her copies' components by name, a level each, and her airscrews' haze's: tc.Speed.ProbeHide hides parts by how their names begin. */
	static const TCHAR* const FarNames[AirFar::Levels] = { TEXT("AirPlaneFar0"), TEXT("AirPlaneFar1"), TEXT("AirPlaneFar2") };
	static const TCHAR* const FarHazeName = TEXT("AirPlaneFarHaze");
	static_assert(HullSkin == AirFar::SheetA && HullPainted == AirFar::InkA && HullGlass == AirFar::Parts, "her inks close to are in the order of her parts far off");

	/** The near shape of an aircraft that wears painted sheets in this battle, and whether she is the new B-17; null for any other. */
	static const FShape* PaintedShapeOf(const FString& Shape, const FAirBattleState& S, bool& bNewB17)
	{
		const FShape* New = S.B17NewOn == 1 ? HullShapeOf(Shape) : nullptr;
		bNewB17 = New != nullptr;
		return New ? New : S.PlaneSkinsOn == 1 ? SkinShapeOf(Shape) : nullptr;
	}
}

/** One of the battle's shapes with its paint on: a mesh a level and one of her airscrews' haze, each one's copies' keys (casting
 * a shadow, or not), and how far the making of it has come. */
struct AAirBattle::FFarPaint
{
	TSharedPtr<FFarSet> Set;
	TSharedPtr<AirHull::FFarLaying, ESPMode::ThreadSafe> Laying;
	FString Shape;
	TArray<UStaticMesh*> Of;
	UStaticMesh* Haze = nullptr;
	FString Keys[AirFar::Levels][2], HazeKey;
	bool bNewB17 = false;
	bool bReady = false;
	bool bFailed = false;
};

void AAirBattle::FarPaintRead()
{
	FarSets.Reset();
	FarPaints.Reset();
	FarKept.Reset();
	if (!State)
	{
		return;
	}
	State->FarPaintOn = 0;
	if (!FLandLive::RuleNow(TEXT("flyFarPaint")))
	{
		return;
	}
	if (State->B17NewOn != 1 && State->PlaneSkinsOn != 1)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: paint on distant aircraft: on, but no aircraft wears painted sheets (the rows New B-17 and Painted aircraft are off), so there is nothing to keep past 300 m."));
		return;
	}
	if (!HullInkOf(TEXT("M_AirHullFar"), TEXT("HullEdition"), AirHull::Edition) || !HullInkOf(TEXT("M_AirHullFarInk"), TEXT("HullEdition"), AirHull::Edition))
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: paint on distant aircraft: on, but M_AirHullFar or M_AirHullFarInk is missing or older than this build (run TC_REBUILD=M_AirHullFar,M_AirHullFarInk Tools/build_content.sh with the editor closed): past 300 m every aircraft as before."));
		return;
	}
	State->FarPaintOn = 1;
	UE_LOG(LogTheater, Display, TEXT("Air battle: paint on distant aircraft: on (the Battle rules card's Paint on distant aircraft, or -TheaterAirFarPaint): painted aircraft keep their sheets past 300 m, coarser from %.0f m and from %.0f m."),
		AirFar::FromM[1], AirFar::FromM[2]);
}

TSharedPtr<AAirBattle::FFarSet> AAirBattle::FarSetFor(const FString& Shape)
{
	bool bNewB17 = false;
	const AirParts::FShape* Near = AirParts::PaintedShapeOf(Shape, *State, bNewB17);
	if (!Near)
	{
		return nullptr;
	}
	const FString Name = bNewB17 ? FString(AirParts::HullKind) : Near->Skin;
	if (const TSharedPtr<FFarSet>* Had = FarSets.Find(Name))
	{
		return *Had;
	}
	const auto Refuse = [this, &Name](const FString& Why)
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: paint on distant aircraft: %s: %s, so past 300 m it flies as before."), *Name, *Why);
		FarSets.Add(Name, TSharedPtr<FFarSet>());
		return TSharedPtr<FFarSet>();
	};
	const TSharedPtr<FSkinSet> Skin = bNewB17 ? TSharedPtr<FSkinSet>() : SkinFor(Name);
	if (bNewB17 ? !HullReady() : !Skin.IsValid())
	{
		return Refuse(TEXT("it does not wear its sheets close to"));
	}
	// (its far skin is her near one taken down, and her marks are told from her file's own points by how many it has: of the
	// same version of both, or not at all)
	FString Why;
	const AirHull::FPackRef Close = bNewB17 ? AirHull::Read(Why) : Skin->Of->Pack;
	const AirHull::FPackRef Pack = AirHull::ReadKind(TEXT("Far/") + (bNewB17 ? FPaths::GetCleanFilename(Name) : Skin->Of->Kind), Why);
	const AirHullPack::Group* Body = Close.IsValid() ? Close->Hull.Find("body") : nullptr;
	if (!Pack.IsValid() || !Pack->Hull.Find("body") || !Body)
	{
		return Refuse(Pack.IsValid() ? FString(TEXT("its far skin has no part named body")) : Why);
	}
	if (Pack->Hull.NearPoints != Close->Hull.NearPoints)
	{
		return Refuse(TEXT("its far skin was made from another version of it (tools/plane-skins/far.py makes it again)"));
	}
	TSharedPtr<FFarSet> Set = MakeShared<FFarSet>();
	Set->Pack = Pack;
	Set->Half = bNewB17 ? Set->Half : AirHullKinds::HalfOf(Body->Low, Body->High);
	Set->bTwoSheets = bNewB17 || Skin->bTwoSheets;
	for (int32 K = 0; K < AirFar::Parts; ++K)
	{
		// (as her inks close to have it: the sheets, the finish, her country's tint, the day's light)
		UMaterialInstanceDynamic* Ink = HullInkOf(K < AirFar::InkA ? TEXT("M_AirHullFar") : TEXT("M_AirHullFarInk"), TEXT("HullEdition"), AirHull::Edition);
		if (!Ink)
		{
			return Refuse(TEXT("its materials could not be made"));
		}
		Ink->CopyParameterOverrides(bNewB17 ? HullInks[K].Get() : Skin->Inks[K]);
		if (K < AirFar::InkA && !bNewB17)
		{
			Ink->SetScalarParameterValue(TEXT("HullRuns"), static_cast<float>(AirHullKinds::RunsOf(Set->Half)));
		}
		FarKept.Add(Ink);
		Set->Inks.Add(Ink);
	}
	FarSets.Add(Name, Set);
	SheenSunOn(Set->Inks);
	FillSkyWas = FLinearColor(-1.0f, -1.0f, -1.0f); // (the sky's light on them as it is next told)
	return Set;
}

TSharedPtr<AAirBattle::FFarPaint> AAirBattle::FarPaint(const FString& Shape)
{
	if (!State || State->FarPaintOn != 1)
	{
		return nullptr;
	}
	bool bNewB17 = false;
	const AirParts::FShape* Near = AirParts::PaintedShapeOf(Shape, *State, bNewB17);
	const AirParts::FShape* Far = AirParts::Shapes().Find(Shape + TEXT("|far"));
	if (!Near || !Far)
	{
		return nullptr;
	}
	const FString Key = bNewB17 ? Shape : AirParts::Wide(AirHullKinds::LaidKey(AirParts::Narrow(Shape)));
	if (const TSharedPtr<FFarPaint>* Had = FarPaints.Find(Key))
	{
		return *Had;
	}
	// (her skin has no airscrews, which are drawn as their haze: where her far shape still has their blades on it, it is let be)
	const TSharedPtr<FFarSet> Set = Far->Screws.Num() > 0 || Near->Screws.Num() == 0 ? FarSetFor(Shape) : TSharedPtr<FFarSet>();
	if (!Set.IsValid())
	{
		FarPaints.Add(Key, TSharedPtr<FFarPaint>());
		return nullptr;
	}
	TSharedPtr<FFarPaint> Fresh = MakeShared<FFarPaint>();
	Fresh->Set = Set;
	Fresh->Shape = Shape;
	Fresh->bNewB17 = bNewB17;
	for (int32 L = 0; L < AirFar::Levels; ++L)
	{
		Fresh->Keys[L][0] = FString::Printf(TEXT("%s|paint%d|shadow"), *Key, L);
		Fresh->Keys[L][1] = FString::Printf(TEXT("%s|paint%d|plain"), *Key, L);
	}
	Fresh->HazeKey = Key + TEXT("|haze");
	// (her type's number among them: her own is not to be read from there)
	AirHull::FPaint Earned, Marks;
	AirParts::HullPaintOf(*Near, static_cast<int32>(Set->Pack->Hull.NearPoints), Earned, Marks);
	Fresh->Laying = AirHull::LayFar(Set->Pack, AirHull::FFrame{ Near->Middle, UnitsPerMetre }, MoveTemp(Earned), MoveTemp(Marks), Set->Half, Set->bTwoSheets);
	FarPaints.Add(Key, Fresh);
	return Fresh;
}

void AAirBattle::FarTick()
{
	if (!State || State->FarPaintOn != 1)
	{
		return;
	}
	for (TPair<FString, TSharedPtr<FFarPaint>>& Pair : FarPaints)
	{
		FFarPaint* Paint = Pair.Value.Get();
		// (a mesh a frame; all that are laid while the opening is held behind its black)
		while (Paint && !Paint->bReady && !Paint->bFailed && Paint->Laying->Done.IsReady())
		{
			TArray<UMaterialInterface*> Inks;
			for (UMaterialInstanceDynamic* Ink : Paint->Set->Inks)
			{
				Inks.Add(Ink);
			}
			UStaticMesh* Made = AirHull::FarMeshOf(this, *Paint->Laying, Paint->Of.Num(), Inks);
			if (!Made)
			{
				Paint->bFailed = true;
				Paint->Laying.Reset();
				UE_LOG(LogTheater, Warning, TEXT("Air battle: paint on distant aircraft: %s: its mesh from %.0f m could not be made, so past 300 m it flies as before."), *Pair.Key, AirFar::FromM[Paint->Of.Num()]);
				break;
			}
			FarKept.Add(Made);
			Paint->Of.Add(Made);
			if (Paint->Of.Num() == AirFar::Levels)
			{
				const AirParts::FShape* Far = AirParts::Shapes().Find(Paint->Shape + TEXT("|far"));
				Paint->Haze = Far ? AirParts::HazeStillOf(this, *Far, ScrewHazeInk()) : nullptr;
				if (Paint->Haze)
				{
					FarKept.Add(Paint->Haze);
				}
				UE_LOG(LogTheater, Display, TEXT("Air battle: paint on distant aircraft: %s: %d triangles from 300 m, %d from %.0f m and %d from %.0f m, with its markings (its far shape in plain paint: %d); %.0f ms on a thread."),
					*Pair.Key, Paint->Laying->Triangles[0], Paint->Laying->Triangles[1], AirFar::FromM[1], Paint->Laying->Triangles[2], AirFar::FromM[2], Far ? Far->Triangles.Num() / 3 : 0, Paint->Laying->Ms);
				Paint->Laying.Reset();
				Paint->bReady = true;
			}
			if (!State->bWarming)
			{
				return;
			}
		}
	}
}

bool AAirBattle::FarDraw(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::PlaneOut& P, const FTransform& Now, double Seen, bool bStopped)
{
	FFarPaint* Paint = Made.Far.Get();
	if (!Paint || !Paint->bReady)
	{
		return false;
	}
	const int32 Level = AirFar::LevelAt(Seen, Made.FarLevel);
	const auto Place = [&Made, &P, &Now](FPlaneCopies& Group)
	{
		Group.Keys.Add(P.Key);
		Group.At.Add(Now);
		Group.Before.Add(Made.bWas ? Made.Was : Now);
	};
	FPlaneCopies* Skin = CopiesFor(Paint->Keys[Level][Made.bShadow ? 0 : 1], Made.bShadow, Paint->Of[Level], nullptr, AirParts::FarNames[Level], AirFar::Numbers);
	if (!Skin)
	{
		return false;
	}
	Place(*Skin);
	const AirFar::Own Own = AirFar::OwnOf(Paint->bNewB17 ? AirHullOwn::DirtOf[AirHullOwn::DirtFor(P.Key)] : AirHullKinds::DirtOf(SkinShare(P.Key)));
	Skin->Own.Append(Own.Of, AirFar::Numbers);
	if (bStopped)
	{
		// (each airscrew by itself then, on her own mesh: the haze of those that turn, and the others' blades standing still)
		if (!Made.bBlades)
		{
			OffOwnMesh(P.Key, Mesh, Made);
			Mesh->SetMeshSectionVisible(0, false);
			Made.bBlades = true;
		}
		Mesh->SetWorldLocationAndRotation(Now.GetLocation(), Now.GetRotation());
		Mesh->SetVisibility(true);
		FarScrews(Made, Mesh, P, true);
	}
	else
	{
		if (!Made.bCopy)
		{
			OffOwnMesh(P.Key, Mesh, Made);
			FarBladesOff(Made, Mesh);
		}
		if (FPlaneCopies* Haze = Level < AirFar::HazeLevels && Paint->Haze ? CopiesFor(Paint->HazeKey, false, Paint->Haze, nullptr, AirParts::FarHazeName) : nullptr)
		{
			if (!Haze->bHaze)
			{
				Haze->bHaze = true;
				Haze->Copies->SetTranslucentSortPriority(ScrewSort());
			}
			Place(*Haze);
		}
	}
	Made.bCopy = !bStopped;
	Made.bLight = false;
	Made.FarLevel = Level;
	Made.Was = Now;
	Made.bWas = true;
	return true;
}

void AAirBattle::FarBladesOff(FPlaneMade& Made, UProceduralMeshComponent* Mesh)
{
	if (Made.bBlades)
	{
		Made.bBlades = false;
		Mesh->SetMeshSectionVisible(0, !Made.bNear);
	}
}

bool AAirBattle::FarStruck(const FPlaneMade& Made, int32 Key) const
{
	return Made.Far.IsValid() && Made.Far->bReady && State && State->HitSkinOn == 1 && MarkHeld.Contains(Key);
}
