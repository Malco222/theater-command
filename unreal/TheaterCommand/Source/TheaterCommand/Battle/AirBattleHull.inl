// The new B-17 as the scene draws her close to (the row "flyB17New", AIR-SCENE.md item 120; Brian, 22 December 2026: "can
// you redo the b-17 bombers to see what it would look like in opus 5.6 now? the graphics look a lot better"). Included by
// AirBattle.cpp alone: the shapes (AirParts::FShape and the map that keeps them) are its own.
//
// Her file (Content/Models/Hull/B17New.json) is a model file as any other: every rule, mark, gun, bay door, airscrew and
// far copy is read from it as from the finer B-17's, whose place she takes (AirShow::FileOf). What changes is her near
// shape: in place of its sections she hangs meshes of her own, wearing painted sheets (Battle/AirHull, which makes them
// once for every one of her, each with three levels): her body, her two bay doors, and, with the row flyGunsTurn, each
// turret, its guns and each hand gun apart, turned as those rows turn theirs. The paint the scene lays on her near shape,
// her country's stars, her number and a group's earned colours, is laid on the skin that is seen, on the painters' threads,
// and made a mesh over her body's.
//
// Off, B17NewRead says nothing and leaves AirShow::NewB17 false, no HullInks are made, and nothing else here does anything:
// the aircraft are made and drawn as before.

#pragma once

#include "Battle/AirGlass.h"
#include "Battle/AirHull.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/PackageName.h"

namespace AirParts
{
	/** Her file, under Content/Models, as AirShow::FileOf names it with the row on. */
	static const TCHAR* const HullKind = TEXT("Hull/B17New");
	/** HullInks' places: her two sheets, the same two under laid paint, and her glass. */
	static constexpr int32 HullSkin = 0, HullPainted = 2, HullGlass = 4, HullInksAll = 5;
	/** The sheet that HullInks' place K wears for a kind of picture ("Colour", "Normal", "Finish"): her A or her B. */
	static FString HullSheetOf(int32 K, const TCHAR* Kind) { return FString::Printf(TEXT("T_B17New_%s_%s"), K % 2 == 0 ? TEXT("A") : TEXT("B"), Kind); }
	/** How far over her skin a strike is laid, metres: over the coats of a star too (AirHullPack::LiftOf), and over what a
	 * further level strays. */
	static constexpr double HullStrikeLiftM = 0.024;
	/** Frames between one bomber's own marks made a mesh and the next's. */
	static constexpr uint64 HullOwnEvery = 4;
	/** How many bombers' own marks are laid at once: some 0.13 s of one thread each on the Mac, so two keep pace with
	 * HullOwnEvery. All two dozen of a box asked in one frame filled the engine's pool, where they were laid then, and the
	 * draw thread's own jobs waited behind them, four frames of 0.12 s (raid logs of 23 and 24 December 2026). On the
	 * painters' own threads (Battle/AirBands.h) they would only keep the aircraft types' paint waiting. */
	static constexpr int32 HullOwnAtOnce = 2;
	/** The most laid before their bombers come near: some 1.8 MB each once laid. */
	static constexpr int32 HullOwnAheadMost = 64;

	// (Waste, 25 December 2026; Brian: "i dont want to compromise the graphics but finding ways to make it run smoother".)
	// Read as a battle opens, B17NewRead.
	static TAutoConsoleVariable<int32> CVarHullAsked(
		TEXT("tc.Speed.HullAsked"), 0,
		TEXT("0 (as it comes): every air battle with the row flyB17New on reads the new B-17's pack (19 MB of file) and loads her six painted sheets (about 100 MB on the chip) as it opens, whether a B-17 flies in it or not. 1: as it opens a battle only looks that they are in the build, and they are read when her meshes are first made: under the opening's black where a B-17 is known to fly, in the frame one first comes near where she joins later, and never in a battle without her. The same to see. Read as a battle opens."),
		ECVF_Default);

	/** Her near shape, where Shape is one of hers as her file has it (its points in the engine's units, never sized). */
	static const FShape* HullShapeOf(const FString& Shape)
	{
		const FShape* Near = Shapes().Find(Shape);
		return Near && Near->Kind == HullKind && Near->Fit == 1.0 && Near->Points.Num() > 0 ? Near : nullptr;
	}

	/** The near shape of any other aircraft that wears painted sheets (FShape::Skin, AirBattleSkins.inl). */
	static const FShape* SkinShapeOf(const FString& Shape)
	{
		const FShape* Near = Shapes().Find(Shape);
		return Near && !Near->Skin.IsEmpty() && Near->Points.Num() > 0 ? Near : nullptr;
	}

	/** A pack's groups as the meshes a battle makes of them, her body's first, and the name each goes by: her bay doors apart,
	 * and her guns apart only where they turn (one mesh the fewer to draw for each that does not). */
	static TArray<TArray<const AirHullPack::Group*>> HullPartsOf(const AirHullPack::Hull& Hull, const AirHullPack::Group& Body, bool bGunsTurn, TArray<FString>& Names)
	{
		TArray<TArray<const AirHullPack::Group*>> Parts;
		Parts.AddDefaulted_GetRef().Add(&Body);
		Names.Add(TEXT("body"));
		for (const AirHullPack::Group& Each : Hull.Groups)
		{
			const FString Name = UTF8_TO_TCHAR(Each.Name.c_str());
			if (&Each == &Body)
			{
				continue;
			}
			if (bGunsTurn || Name.StartsWith(TEXT("bay.")))
			{
				Parts.AddDefaulted_GetRef().Add(&Each);
				Names.Add(Name);
			}
			else
			{
				Parts[0].Add(&Each);
			}
		}
		return Parts;
	}

	/** What the scene painted on a near shape whose first Own points are its file's: its markings, laid after its file's own
	 * points, and a group's earned colours, whose new corners come after those (UnitColoursLay's Earned, 1 where the colour is a
	 * group's). bNumber: with its type's number among its markings; left out for a type each of whom has her own. */
	static void HullPaintOf(const FShape& Near, int32 Own, AirHull::FPaint& Earned, AirHull::FPaint& Marks, bool bNumber = true)
	{
		const bool bEarned = Near.Earned.Num() == Near.Points.Num();
		const auto InNumber = [&Near](int32 I) { return Near.Numbers.ContainsByPredicate([I](const FMiniatureMesh::FNumberAt& Each) { return I >= Each.First && I < Each.End; }); };
		const auto Code = [&Near, bEarned](int32 I) { return bEarned ? Near.Earned[I] : static_cast<uint8>(0); };
		for (int32 T = 0; T + 2 < Near.Triangles.Num(); T += 3)
		{
			const int32 Corners[3] = { Near.Triangles[T], Near.Triangles[T + 1], Near.Triangles[T + 2] };
			const uint8 Codes[3] = { Code(Corners[0]), Code(Corners[1]), Code(Corners[2]) };
			const bool bMark = Corners[0] >= Own && Corners[1] >= Own && Corners[2] >= Own && Codes[0] == 0 && Codes[1] == 0 && Codes[2] == 0;
			if ((!bMark && !(Codes[0] == 1 && Codes[1] == 1 && Codes[2] == 1)) || (bMark && !bNumber && InNumber(Corners[0])))
			{
				continue;
			}
			// (a marking's slabs are left their undersides and rims by the way each triangle faces, as FMiniatureMesh::Face
			// winds it: a curved one's corners all carry the way out)
			const FVector& C = Near.Points[Corners[2]];
			const FVector Facing = FVector::CrossProduct(Near.Points[Corners[1]] - C, Near.Points[Corners[0]] - C).GetSafeNormal();
			if (bMark && Facing.IsNearlyZero())
			{
				continue;
			}
			AirHull::FPaint& Into = bMark ? Marks : Earned;
			for (const int32 Corner : Corners)
			{
				Into.Points.Add(Near.Points[Corner]);
				Into.Facings.Add(bMark ? Facing : Near.Normals[Corner]);
				Into.Colours.Add(Near.Colors[Corner]);
			}
		}
	}

	/** The most numbers laid before their aircraft come near (item 138): the figures alone, a few thousand triangles each. */
	static constexpr int32 SkinOwnAheadMost = 128;
	/** How many coats a number goes on top of, laid apart from the rest: a marking that reaches under it, and its group's
	 * colours where it wears them. */
	static int32 NumberCoats(const FShape& Near) { return Near.Earned.Num() == Near.Points.Num() ? 2 : 1; }

	/** A number painted where the type's stands on a near shape and in its ink, in the shape's own frame, drawn and taken as the
	 * type's is (item 138). */
	static void NumberPaintOf(const FShape& Near, int32 Number, AirHull::FPaint& Into)
	{
		FMiniatureMesh Painted;
		for (const FMiniatureMesh::FNumberAt& Each : Near.Numbers)
		{
			if (Near.Colors.IsValidIndex(Each.First))
			{
				Painted.PaintedNumerals(Each.Where, Each.High, Number, Each.Facing, FLinearColor(Near.Colors[Each.First]));
			}
		}
		AirHull::FPaint None;
		HullPaintOf(ShapeOf(Painted, FVector::ZeroVector, 1.0), 0, None, Into);
	}
}

UMaterialInstanceDynamic* AAirBattle::HullInkOf(const TCHAR* Name, const TCHAR* Sentinel, float Edition)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Materials/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInstanceDynamic* Ink = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
	// (the stale-asset sentinel, never set by the game: one built before this build's nodes holds another)
	return Ink && FMath::Abs(Ink->K2_GetScalarParameterValue(Sentinel) - Edition) <= 0.001f ? Ink : nullptr;
}

UMaterialInstanceDynamic* AAirBattle::HullPaneOf()
{
	UMaterialInstanceDynamic* Pane = HullInkOf(TEXT("M_AirGlass"), TEXT("GlassEdition"), static_cast<float>(AirGlass::Edition));
	if (Pane)
	{
		const AirGlass::Tune PaneLook = AirGlass::Tune();
		Pane->SetScalarParameterValue(TEXT("GlassVeil"), static_cast<float>(PaneLook.Veil));
		Pane->SetScalarParameterValue(TEXT("GlassFace"), static_cast<float>(PaneLook.Face));
		Pane->SetScalarParameterValue(TEXT("GlassRim"), static_cast<float>(PaneLook.Rim));
	}
	return Pane;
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
	HullOwnWants.Reset();
	HullOwnFrom = 0;
	HullOwnsAhead = 0;
	bHullOwnsSaid = false;
	SkinOwns.Reset();
	SkinOwnsAhead = 0;
	HullDirts.Reset();
	HullTornMeshes.Reset();
	HullTearing.Reset();
	HullSootMeshes.Reset();
	HullSoots.Reset();
	HullTears.Reset();
	for (TPair<int32, FHullPiece>& Piece : HullPieces)
	{
		HullPieceDrop(Piece.Value);
	}
	HullPieces.Reset();
	bHullTried = false;
	bHullAsked = false;
	bHullSheets = false;
	HullSkyWas = FLinearColor(-1.0f, -1.0f, -1.0f);
	HullBelowWas = FLinearColor(-1.0f, -1.0f, -1.0f);
	HullSunWas = FLinearColor(0.0f, 0.0f, 0.0f, -1.0f);
	if (!State)
	{
		return;
	}
	State->B17NewOn = 0;
	State->TornOffOn = 0;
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
	// (tc.Speed.HullAsked: with it on her pack and her sheets are only looked for here, and read by HullSheets when her
	// meshes are first made, HullReady; a battle without a B-17 never reads them)
	bHullAsked = AirParts::CVarHullAsked.GetValueOnGameThread() != 0;
	FString Why;
	AirHull::FPackRef Pack;
	if (bHullAsked)
	{
		if (!FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Models") / (FString(AirParts::HullKind) + TEXT(".hull"))))
		{
			Refuse(TEXT("Content/Models/Hull/B17New.hull is not in the build"));
			return;
		}
	}
	else
	{
		Pack = AirHull::Read(Why);
		if (!Pack.IsValid())
		{
			Refuse(Why);
			return;
		}
	}
	for (int32 K = 0; K < AirParts::HullGlass; ++K)
	{
		const TCHAR* const Name = K < AirParts::HullPainted ? TEXT("M_AirHull") : TEXT("M_AirHullInk");
		UMaterialInstanceDynamic* Ink = HullInkOf(Name, TEXT("HullEdition"), AirHull::Edition);
		if (!Ink)
		{
			Refuse(FString::Printf(TEXT("/Game/Campaign/Materials/%s is missing or older than this build (run TC_REBUILD=%s Tools/build_content.sh with the editor closed)"), Name, Name));
			return;
		}
		for (const TCHAR* Kind : { TEXT("Colour"), TEXT("Normal"), TEXT("Finish") })
		{
			const FString Sheet = AirParts::HullSheetOf(K, Kind);
			if (bHullAsked)
			{
				// (the ink keeps the material's own small stand-in until HullSheets puts hers in)
				if (!FPackageName::DoesPackageExist(FString(TEXT("/Game/Campaign/Textures/Air/")) + Sheet))
				{
					Refuse(FString::Printf(TEXT("/Game/Campaign/Textures/Air/%s is missing (run TC_REBUILD=M_AirHull Tools/build_content.sh with the editor closed)"), *Sheet));
					return;
				}
				continue;
			}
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
	bHullSheets = !bHullAsked;
	UMaterialInstanceDynamic* Pane = HullPaneOf();
	if (!Pane)
	{
		Refuse(TEXT("/Game/Campaign/Materials/M_AirGlass is missing or older than this build (run TC_REBUILD=M_AirGlass Tools/build_content.sh with the editor closed)"));
		return;
	}
	HullInks.Add(Pane);
	State->B17NewOn = 1;
	AirShow::SetNewB17(true);
	State->TornOffOn = FLandLive::RuleNow(TEXT("flyTornOff")) ? 1 : 0;
	if (bHullAsked)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: new B-17: on (the Battle rules card's New B-17, or -TheaterAirB17New): her pack and her six painted sheets are in the build, and are read when her meshes are first made (tc.Speed.HullAsked); at most %d of her drawn close to in a battle (-TheaterAirB17FineNear=N)."), HullNearMost());
		return;
	}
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

bool AAirBattle::NearShared(const FPlaneMade& Made) const
{
	if (Made.bNearMade)
	{
		return Made.bHull; // (one whose meshes could not be made has a near shape of her own, and keeps it)
	}
	if (Made.bFine)
	{
		return State && State->B17NewOn == 1 && HullMeshes.Num() > 0 && AirParts::HullShapeOf(Made.Shape) != nullptr;
	}
	return Made.bPlanesFine && SkinWorn(Made.Shape);
}

double AAirBattle::NearAway(const FPlaneMade& Made, double Away) const
{
	return (Made.bFine || Made.bPlanesFine) && NearShared(Made) ? AirNearest::Seen(Away, NearLens) : Away;
}

void AAirBattle::NearRoomFor(const std::vector<AirShow::PlaneOut>& Drawn, const FVector& EyeAt)
{
	NearKeys.clear();
	std::vector<AirNearest::Ask> B17s, Others;
	for (const AirShow::PlaneOut& P : Drawn)
	{
		const FPlaneMade* Made = P.bShown ? PlaneMade.Find(P.Key) : nullptr;
		if (!Made || !Made->bTwoShapes || !(Made->bFine || Made->bPlanesFine))
		{
			continue;
		}
		const double Away = FVector::Dist(World(P.At.X, P.At.Y, P.At.Z), EyeAt) / UnitsPerMetre;
		if (AirNearest::Wanted(Made->bNear || FarStruck(*Made, P.Key), Made->bBay && P.Bay > 0.0, NearAway(*Made, Away)) && NearShared(*Made))
		{
			(Made->bFine ? B17s : Others).push_back(AirNearest::Ask{ P.Key, Away, Made->bNear, Made->bNearMade });
		}
	}
	const int32 MostB17s = B17FineNearMost(), MostOthers = FMath::Max(HullNearMost(), PlanesFineNearMost());
	if (!bNearRoomSaid && (static_cast<int32>(B17s.size()) > MostB17s || static_cast<int32>(Others.size()) > MostOthers))
	{
		bNearRoomSaid = true;
		UE_LOG(LogTheater, Display, TEXT("Air battle: %d B-17s and %d other finer bombers near the eye at once: the nearest %d and %d are drawn close to, the rest on their far shapes until they are among them (-TheaterAirB17FineNear=N)."),
			static_cast<int32>(B17s.size()), static_cast<int32>(Others.size()), MostB17s, MostOthers);
	}
	AirNearest::Take(B17s, MostB17s, NearKeys);
	AirNearest::Take(Others, MostOthers, NearKeys);
	std::sort(NearKeys.begin(), NearKeys.end());
}

void AAirBattle::HullFinish(UMaterialInstanceDynamic& Ink, bool bSkin, const AirHull::FLook& Look) const
{
	Ink.SetScalarParameterValue(TEXT("Roughness"), PaintRoughness);
	Ink.SetScalarParameterValue(TEXT("SheenFloor"), Look.Floor);
	Ink.SetScalarParameterValue(TEXT("SheenSpec"), Look.Spec);
	Ink.SetScalarParameterValue(TEXT("HullTone"), bSkin ? Look.Tone : Look.Marks);
	Ink.SetScalarParameterValue(TEXT("InkThrough"), Look.Through); // (M_AirHullInk's: the painted sheets have none)
	Ink.SetScalarParameterValue(TEXT("Specular"), PaintSpecular);
	Ink.SetScalarParameterValue(TEXT("FillMirror"), State->SkyFillOn == 1 && bPlaneInksAir ? static_cast<float>(FillMirror) : 0.0f);
}

UMaterialInstanceDynamic* AAirBattle::HullShade(UMaterialInstanceDynamic& Ink, bool bSkin, const AirHull::FLook& Look, const AirHullOwn::Dirt& Each)
{
	UMaterialInstanceDynamic* Shade = UMaterialInstanceDynamic::Create(Ink.Parent.Get(), this);
	Shade->CopyParameterOverrides(&Ink);
	if (bSkin)
	{
		Shade->SetScalarParameterValue(TEXT("HullWorn"), Each.Worn);
		Shade->SetScalarParameterValue(TEXT("HullLean"), Each.Lean);
		Shade->SetScalarParameterValue(TEXT("HullPhase"), Each.Phase);
		// (one worn further has more soot and grime, not brighter chips)
		Shade->SetScalarParameterValue(TEXT("HullMost"), Each.Worn > 0.0f ? 0.35f : 4.0f);
		Shade->SetScalarParameterValue(TEXT("HullTone"), Look.Tone * Each.Tone);
	}
	else
	{
		Shade->SetScalarParameterValue(TEXT("HullTone"), Look.Marks * Each.Marks / AirHullOwn::MarksPainted);
		Shade->SetScalarParameterValue(TEXT("InkThrough"), Look.Through * Each.Through);
	}
	return Shade;
}

bool AAirBattle::HullSheets()
{
	if (bHullSheets)
	{
		return true;
	}
	// (tc.Speed.HullAsked: her six sheets into her four inks, and her pack read, now that one of her is to be made. Before
	// any ink is copied for a way she is worn, HullShade, or for the far ones, AirBattleFar.inl: a copy takes what its ink holds)
	const double Began = FPlatformTime::Seconds();
	for (int32 K = 0; K < AirParts::HullGlass; ++K)
	{
		for (const TCHAR* Kind : { TEXT("Colour"), TEXT("Normal"), TEXT("Finish") })
		{
			const FString Sheet = AirParts::HullSheetOf(K, Kind);
			UTexture2D* Picture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Textures/Air/%s.%s"), *Sheet, *Sheet), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Picture)
			{
				UE_LOG(LogTheater, Warning, TEXT("Air battle: new B-17: /Game/Campaign/Textures/Air/%s could not be read (run TC_REBUILD=M_AirHull Tools/build_content.sh with the editor closed), so close to she is drawn by her model file's plain shape."), *Sheet);
				return false;
			}
			HullInks[K]->SetTextureParameterValue(Kind, Picture);
		}
	}
	const double Read = FPlatformTime::Seconds();
	FString Why;
	const AirHull::FPackRef Pack = AirHull::Read(Why);
	if (!Pack.IsValid())
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: new B-17: %s, so close to she is drawn by her model file's plain shape."), *Why);
		return false;
	}
	bHullSheets = true;
	UE_LOG(LogTheater, Display, TEXT("Air battle: new B-17: a B-17 flies, so her six painted sheets are read now, %.0f ms, and her pack, %.0f ms, %s (tc.Speed.HullAsked)."),
		1000.0 * (Read - Began), 1000.0 * (FPlatformTime::Seconds() - Read), State->bWarming ? TEXT("under the opening's black") : TEXT("in the battle, as one that was not known of as it opened is first made"));
	return true;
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
	if (!HullSheets())
	{
		return false;
	}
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
		HullFinish(*HullInks[K], K < AirParts::HullPainted, Look);
	}
	// (each of the dozen ways she is worn, AirHullOwn::DirtOf: her two sheets and the two under laid paint; -TheaterAirHullLook's
	// tone and marks are told of one as worn as she is painted, each of these keeps its share)
	for (const AirHullOwn::Dirt& Each : AirHullOwn::DirtOf)
	{
		for (int32 K = 0; K < AirParts::HullGlass; ++K)
		{
			HullDirts.Add(HullShade(*HullInks[K], K < AirParts::HullPainted, Look, Each));
		}
	}
	FString Why;
	const AirHull::FPackRef Pack = AirHull::Read(Why);
	const AirHullPack::Group* Body = Pack.IsValid() ? Pack->Hull.Find("body") : nullptr;
	if (!Body)
	{
		return false;
	}
	const bool bGunsTurn = State->GunsTurnOn == 1;
	const TArray<TArray<const AirHullPack::Group*>> Parts = AirParts::HullPartsOf(Pack->Hull, *Body, bGunsTurn, HullNames);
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
	if (!State->bWarming)
	{
		HullTearReady(); // (the row "flyTornOff": nothing with it off. Under the opening's black, last of all: WarmShapes)
	}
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
	// (her shape first: any other aircraft's is told here too, and with tc.Speed.HullAsked her pack is not read for those)
	const AirParts::FShape* Near = AirParts::HullShapeOf(Shape);
	if (!Near)
	{
		return;
	}
	FString Why;
	const AirHull::FPackRef Pack = AirHull::Read(Why);
	if (!Pack.IsValid())
	{
		return;
	}
	AirHull::FPaint Earned, Marks;
	AirParts::HullPaintOf(*Near, static_cast<int32>(Pack->Hull.NearPoints), Earned, Marks);
	HullLayings.Add(Shape, AirHull::Lay(Pack, AirHull::FFrame{ Near->Middle, UnitsPerMetre }, MoveTemp(Earned), MoveTemp(Marks), State->TornOffOn == 1));
}

void AAirBattle::HullOwnBegin()
{
	int32 Laying = 0;
	for (const TPair<int32, TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>>& Pair : HullOwns)
	{
		Laying += Pair.Value->Done.IsReady() ? 0 : 1;
	}
	if (!bHullOwnsSaid && HullOwnsAhead + SkinOwnsAhead > 0 && Laying == 0 && HullOwnWants.Num() == 0)
	{
		bHullOwnsSaid = true;
		UE_LOG(LogTheater, Display, TEXT("Air battle: new B-17: what each bomber of the raid wears of her own is laid: %d of them, %d before they came near. Painted aircraft: each one's own number laid: %d of them, %d before."),
			HullOwns.Num() - SkinOwns.Num(), HullOwnsAhead, SkinOwns.Num(), SkinOwnsAhead);
	}
	for (; HullOwnWants.Num() > 0; ++Laying)
	{
		int32 Key = -1;
		FHullWant Want;
		for (const TPair<int32, FHullWant>& Pair : HullOwnWants)
		{
			if (Key < 0 || AirNearest::Before(Pair.Value.bAhead, Pair.Value.Away, Want.bAhead, Want.Away))
			{
				Key = Pair.Key;
				Want = Pair.Value;
			}
		}
		if (!AirNearest::MayBegin(Want.bAhead, Laying, AirParts::HullOwnAtOnce))
		{
			break;
		}
		HullOwnWants.Remove(Key);
		if (!Want.Painted.IsEmpty())
		{
			SkinNumber(Key, Want);
			continue;
		}
		FString Why;
		const AirHull::FPackRef Pack = AirHull::Read(Why);
		if (!Pack.IsValid())
		{
			break;
		}
		const auto Flown = State->Show.Groups().find(Want.Group); // (one named for a group of the war wears its marks)
		HullOwns.Add(Key, AirHull::LayOwn(Pack, AirHullOwn::Of(Want.Group, Key - FMath::Max(0, State->Show.FirstKey(Want.Group)), Flown != State->Show.Groups().end() ? Flown->second.Name : std::string(), Key), Want.Under, UnitsPerMetre, State->TornOffOn == 1));
		HullOwnsAhead += Want.bAhead ? 1 : 0;
	}
	HullOwnWants.Reset(); // (those still without ask again as this frame draws them)
}

void AAirBattle::HullAhead(const FPlaneMade& Made, const AirShow::PlaneOut& P, double Away)
{
	// (after the opening: the country and the take-off's field are being painted on the same threads. One that is going down
	// is let be: if she is near she asks for herself)
	if (!State || State->B17NewOn != 1 || State->bWarming || LandPainting.IsValid() || HomePainting.IsValid() || HullMeshes.Num() == 0
		|| HullOwnsAhead >= AirParts::HullOwnAheadMost || P.bFalling || P.bOnGround || HullOwns.Contains(P.Key))
	{
		return;
	}
	if (const AirParts::FShape* Near = AirParts::HullShapeOf(Made.Shape))
	{
		HullOwnWants.Add(P.Key, FHullWant{ P.Group, Near->Earned.Num() == Near->Points.Num() ? 1 : 0, Away, true });
	}
}

void AAirBattle::HullTick()
{
	HullPiecesTick(); // (the row "flyTornOff": those no longer falling taken down; nothing with it off)
	if (!State || (State->B17NewOn != 1 && State->PlaneSkinsOn != 1))
	{
		return;
	}
	HullOwnBegin(); // (hers, and any painted aircraft's own number: AirBattleSkins.inl)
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
		if (!State || State->RealWreckOn != 1)
		{
			// (else kept: what falls off her wears it, AirBattleWreck.inl)
			Laying.Ink = AirHullPack::Ink();
			Laying.Far = AirHullPack::Ink();
		}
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
		const bool bPainted = SkinOwns.Contains(Pair.Key);
		if (Laying.bMade || !Laying.Done.IsReady() || (!bPainted && !HullReady()))
		{
			continue;
		}
		TArray<UMaterialInterface*> Inks;
		const UStaticMesh* Body = nullptr;
		if (bPainted && !SkinOwnInks(Pair.Key, Inks, Body))
		{
			continue;
		}
		if (!bPainted)
		{
			Inks = { HullInks[AirParts::HullPainted].Get(), HullInks[AirParts::HullPainted + 1].Get() };
			Body = HullMeshes[0].Get();
		}
		Laying.bMade = true;
		const double Began = FPlatformTime::Seconds();
		if (UStaticMesh* Made = AirHull::InkMeshOf(this, Laying.Filled.Get(), Inks, Body))
		{
			HullInkMeshes.Add(Made);
			Laying.Mesh = Made;
		}
		// (said of the first and of one that took long; of the rest only to one who asks)
		const double Took = 1000.0 * (FPlatformTime::Seconds() - Began);
		const FString Said = FString::Printf(TEXT("Air battle: %s %d wears of her own: %d triangles close to and %d from %.0f m, %.0f ms on a thread, its mesh %.1f ms."),
			bPainted ? TEXT("painted aircraft: what aircraft") : TEXT("new B-17: what bomber"), Pair.Key, static_cast<int32>(Laying.Ink.Triangles()), static_cast<int32>(Laying.Far.Triangles()), AirHull::LevelFromM[1], Laying.Ms, Took);
		if (HullOwnFrom == 0 || Took > 8.0)
		{
			UE_LOG(LogTheater, Display, TEXT("%s"), *Said);
		}
		else
		{
			UE_LOG(LogTheater, Verbose, TEXT("%s"), *Said);
		}
		HullOwnFrom = GFrameCounter + AirParts::HullOwnEvery;
		if (!bPainted || State->RealWreckOn != 1)
		{
			// (else a number is kept: the part of her that falls with it on wears it, AirBattleWreck.inl)
			Laying.Ink = AirHullPack::Ink();
			Laying.Far = AirHullPack::Ink();
		}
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
	for (UStaticMesh* Each : HullMeshes)
	{
		Made.HullParts.Add(HullHung(Mesh, Each, Key, Near->Middle, Made.bShadow));
	}
	Made.HullGone = 0;
	return true;
}

void AAirBattle::HullDirty(UStaticMeshComponent* Part, int32 Key) const
{
	const int32 From = AirHullOwn::DirtFor(Key) * AirParts::HullGlass;
	for (int32 Slot = 0; HullDirts.IsValidIndex(From + AirParts::HullGlass - 1) && Slot < Part->GetNumMaterials(); ++Slot)
	{
		for (int32 K = 0; K < AirParts::HullGlass; ++K)
		{
			if (Part->GetMaterial(Slot) == HullInks[K])
			{
				Part->SetMaterial(Slot, HullDirts[From + K].Get());
				break;
			}
		}
	}
}

UStaticMeshComponent* AAirBattle::HullHung(USceneComponent* To, UStaticMesh* Each, int32 Key, const FVector& Middle, bool bShadow)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("AirHull_%d"), Key)));
	Part->SetupAttachment(To);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCastShadow(bShadow);
	Part->LightingChannels.bChannel1 = true;
	Part->SetTranslucentSortPriority(ScrewSort()); // (her glass, among the see-through things as her airscrews are)
	Part->SetStaticMesh(Each);
	HullDirty(Part, Key);
	// (her meshes about her file's own origin, her shape about its middle)
	Part->SetRelativeLocation(-Middle);
	Part->RegisterComponent();
	return Part;
}

void AAirBattle::HullTurn(FPlaneMade& Made, const FString& Part, const FVector& Middle, const FVector& Pivot, const FQuat& Turn)
{
	const int32 K = HullNamesOf(Made).IndexOfByKey(Part);
	if (Made.HullGone == 0 && Made.HullParts.IsValidIndex(K) && Made.HullParts[K].IsValid())
	{
		Made.HullParts[K]->SetRelativeLocationAndRotation(Pivot + Turn.RotateVector(-Middle - Pivot), Turn);
	}
}

UStaticMeshComponent* AAirBattle::HullOver(UStaticMesh* Laid, USceneComponent* To, int32 Key, const FVector& Middle)
{
	if (!Laid)
	{
		return nullptr;
	}
	UStaticMeshComponent* Ink = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), TEXT("AirHullInk")));
	Ink->SetupAttachment(To);
	Ink->SetMobility(EComponentMobility::Movable);
	Ink->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ink->SetCastShadow(false);
	Ink->LightingChannels.bChannel1 = true;
	Ink->SetStaticMesh(Laid);
	HullDirty(Ink, Key);
	Ink->SetRelativeLocation(-Middle);
	Ink->RegisterComponent();
	return Ink;
}

void AAirBattle::HullFly(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::PlaneOut& P, double Away)
{
	const AirParts::FShape* Near = Made.bHull ? AirParts::HullShapeOf(Made.Shape) : nullptr;
	if (!Near)
	{
		return;
	}
	// (the row "flyTornOff": what has gone of her since, and what that leaves of the paint over her)
	if (State->TornOffOn == 1)
	{
		const int32 Gone = HullTorn(Made, P) ? AirHullTear::Lost((P.Gone & AirShow::PartPort) != 0, (P.Gone & AirShow::PartStarboard) != 0, (P.Gone & AirShow::PartTail) != 0, P.GoneAt) : 0;
		if ((Made.HullGone & ~Gone) != 0)
		{
			Made.Span = -1.0; // (a battle sought back to before it: made again whole, PlaneMesh, the next frame)
			return;
		}
		// (one with no paint over her, not laid yet or she herself made again this frame, has none that could blink off)
		const bool bBare = !Made.HullInk.IsValid() && !Made.HullOwnInk.IsValid();
		if (Gone != Made.HullGone && (bBare || HullMayTear(Made, P.Key, Gone)))
		{
			HullTear(Made, Mesh, Near->Middle, P.Key, Gone);
		}
	}
	const auto LaidOf = [this, &Made](const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>& Laying) -> UStaticMesh*
	{
		return Made.HullGone != 0 ? HullCut(Laying, AirHullTear::AllParts & ~Made.HullGone) : Laying.IsValid() && Laying->bMade ? Laying->Mesh.Get() : nullptr;
	};
	// (the paint over her, once it is laid)
	if (!Made.HullInk.IsValid())
	{
		const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>* Laying = HullLayings.Find(Made.Shape);
		Made.HullInk = Laying ? HullOver(LaidOf(*Laying), Mesh, P.Key, Near->Middle) : nullptr;
	}
	// (and what no other of the raid wears: her group's keys run on from its first, so its squadrons and its letters do too)
	if (!Made.HullOwnInk.IsValid())
	{
		if (SkinOwns.Remove(P.Key) > 0)
		{
			HullOwns.Remove(P.Key); // (the number of a painted aircraft she stood in as before the scene named her)
		}
		if (const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>* Own = HullOwns.Find(P.Key))
		{
			Made.HullOwnInk = HullOver(LaidOf(*Own), Mesh, P.Key, Near->Middle);
		}
		else
		{
			HullOwnWants.Add(P.Key, FHullWant{ P.Group, Near->Earned.Num() == Near->Points.Num() ? 1 : 0, Away, false });
		}
	}
	// (the soot behind each engine that is dead: AirShow's own count of how far it has come)
	for (int32 Engine = 1; State->TornOffOn == 1 && Engine <= 4; ++Engine)
	{
		if ((Made.HullGone >> AirHullTear::PartOfEngine(Engine) & 1) != 0)
		{
			continue; // (gone with its wing: HullPiece hangs it there)
		}
		const bool bDead = std::find(P.DeadEngines.begin(), P.DeadEngines.end(), Engine) != P.DeadEngines.end();
		const int32 Sooted = !bDead || P.Soot < 0.02 ? 0 : P.Soot < 0.3 ? 1 : P.Soot < 0.75 ? 2 : AirHull::SootStages;
		TWeakObjectPtr<UStaticMeshComponent>& Hung = Made.HullSoot[Engine - 1];
		if (Sooted == Made.HullSootAt[Engine - 1] && (Sooted == 0) == !Hung.IsValid())
		{
			continue;
		}
		UStaticMesh* Black = Sooted > 0 ? HullSootOf(Engine, Sooted) : nullptr;
		if (Sooted > 0 && !Black)
		{
			continue; // (being made: as it was till then)
		}
		if (Hung.IsValid())
		{
			Hung->DestroyComponent();
		}
		Hung = Black ? HullHung(Mesh, Black, P.Key, Near->Middle, false) : nullptr;
		Made.HullSootAt[Engine - 1] = Sooted;
	}
	HullShow(Made, true);
	if (Made.HullGone != 0)
	{
		return; // (her doors and guns are as they were on what is left of her)
	}
	HullBay(Made, P.Bay);
}

void AAirBattle::HullBay(FPlaneMade& Made, double Bay)
{
	// Her bay doors as the flight core has them, turned only when they have moved: each of her file's doors by the part of
	// hers that hangs at its hinge.
	const AirParts::FShape* Moved = !Made.bBay || FMath::Abs(Bay - Made.BayShown) <= 0.004 ? nullptr : Made.Skin.IsValid() ? AirParts::SkinShapeOf(Made.Shape) : AirParts::HullShapeOf(Made.Shape);
	if (Moved && Moved->Doors.Num() == 2)
	{
		const AirParts::FShape& Near = *Moved;
		const AirHull::FPackRef Pack = HullPackOf(Made);
		const AirHull::FFrame Frame{ Near.Middle, UnitsPerMetre };
		for (const AirParts::FShape::FPiece& Door : Near.Doors)
		{
			FString Part;
			double Nearest = TNumericLimits<double>::Max();
			for (const FString& Name : HullNamesOf(Made))
			{
				const AirHullPack::Group* Group = Pack.IsValid() && Name.StartsWith(TEXT("bay.")) ? Pack->Hull.Find(TCHAR_TO_UTF8(*Name)) : nullptr;
				const double Off = Group ? FVector::Dist(Frame.Place({ Group->Pivot[0], Group->Pivot[1], Group->Pivot[2] }), Door.Pivot) : Nearest;
				if (Off < Nearest)
				{
					Nearest = Off;
					Part = Name;
				}
			}
			HullTurn(Made, Part, Near.Middle, Door.Pivot, FQuat(Door.Axis, FMath::DegreesToRadians(FMath::Clamp(Bay, 0.0, 1.0) * FMath::Min(80.0, Door.Most))));
		}
		Made.BayShown = Bay;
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
	for (const TWeakObjectPtr<UStaticMeshComponent>& Ink : { Made.HullInk, Made.HullOwnInk, Made.HullSoot[0], Made.HullSoot[1], Made.HullSoot[2], Made.HullSoot[3] })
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
	for (TWeakObjectPtr<UStaticMeshComponent>* Ink : { &Made.HullInk, &Made.HullOwnInk, &Made.HullSoot[0], &Made.HullSoot[1], &Made.HullSoot[2], &Made.HullSoot[3] })
	{
		if (Ink->IsValid())
		{
			(*Ink)->DestroyComponent();
		}
		Ink->Reset();
	}
	for (int32& Sooted : Made.HullSootAt)
	{
		Sooted = 0;
	}
	for (const TWeakObjectPtr<UProceduralMeshComponent>& Screw : Made.HullLoose)
	{
		if (Screw.IsValid())
		{
			Screw->DestroyComponent();
		}
	}
	Made.HullLoose.Reset();
	Made.HullGone = 0;
	Made.Skin.Reset();
	Made.bHull = false;
}

bool AAirBattle::HullStrikes(FPlaneMade& Made, const TArray<int32>& Loose)
{
	const AirParts::FShape* Near = !Made.bHull ? nullptr : Made.Skin.IsValid() ? AirParts::SkinShapeOf(Made.Shape) : AirParts::HullShapeOf(Made.Shape);
	// (asked only for one on her meshes: for any other aircraft HullPackOf would read the new B-17's pack, tc.Speed.HullAsked)
	const AirHull::FPackRef Pack = Near ? HullPackOf(Made) : AirHull::FPackRef();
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

TArray<FVector> AAirBattle::PanesOf(const FPlaneMade& Made, UProceduralMeshComponent* Mesh) const
{
	TArray<FVector> Panes;
	if (Made.bTwoShapes && !Made.bNear)
	{
		return Panes; // (a far shape's glass is a few pixels of paint)
	}
	if (Made.bHull)
	{
		// (her pack's own, the new B-17's or a painted type's, with the row "flyGlass" off too)
		const AirParts::FShape* Near = Made.Skin.IsValid() ? AirParts::SkinShapeOf(Made.Shape) : AirParts::HullShapeOf(Made.Shape);
		const AirHull::FPackRef Pack = HullPackOf(Made);
		if (!Near || !Pack.IsValid())
		{
			return Panes;
		}
		const AirHull::FFrame Frame{ Near->Middle, UnitsPerMetre };
		for (const AirHullPack::Group& Group : Pack->Hull.Groups)
		{
			const AirHullPack::Piece& Glass = Group.Of[0][AirHullPack::Glass];
			for (size_t K = 0; K < Glass.Corners.size(); ++K)
			{
				const float* From = &Glass.At[static_cast<size_t>(Glass.Corners[K]) * 3];
				Panes.Add(Frame.Place({ From[0], From[1], From[2] }));
			}
		}
		return Panes;
	}
	// (the row "flyGlass": section 7 of her mesh, her panes turned with their guns)
	if (const FProcMeshSection* Glass = Made.bGlass && Mesh ? Mesh->GetProcMeshSection(7) : nullptr)
	{
		for (const uint32 Corner : Glass->ProcIndexBuffer)
		{
			Panes.Add(Glass->ProcVertexBuffer[static_cast<int32>(Corner)].Position);
		}
		return Panes;
	}
	// (painted glass: which of her file's points are panes', read once a type when the first of them is struck)
	const AirParts::FShape* Near = AirParts::Shapes().Find(Made.Shape);
	if (!Near || Near->Kind.IsEmpty())
	{
		return Panes;
	}
	static TMap<FString, TArray<bool>> Painted;
	const TArray<bool>* Of = Painted.Find(Near->Kind);
	if (!Of)
	{
		TArray<bool> Fresh;
		FString Text;
		if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Models") / (Near->Kind + TEXT(".json")))))
		{
			const std::string FileText(TCHAR_TO_UTF8(*Text));
			const AirGlass::Paints Are = AirGlass::PaintsOf(FileText);
			for (const int Paint : AirScrew::NearPaints(FileText))
			{
				Fresh.Add(Are.At(Paint) == AirGlass::Sort::Pane);
			}
		}
		Of = &Painted.Add(Near->Kind, MoveTemp(Fresh));
	}
	for (int32 T = 0; T + 2 < Near->Triangles.Num(); T += 3)
	{
		const int32 A = Near->Triangles[T], B = Near->Triangles[T + 1], C = Near->Triangles[T + 2];
		if (A < Of->Num() && B < Of->Num() && C < Of->Num() && (*Of)[A] && (*Of)[B] && (*Of)[C])
		{
			Panes.Append({ Near->Points[A], Near->Points[B], Near->Points[C] });
		}
	}
	return Panes;
}

void AAirBattle::HullAround(const FPlaneMade& Made, const FVector& At, double Reach, TArray<FVector>& Into) const
{
	const AirParts::FShape* Near = !Made.bHull ? nullptr : Made.Skin.IsValid() ? AirParts::SkinShapeOf(Made.Shape) : AirParts::HullShapeOf(Made.Shape);
	// (asked only for one on her meshes: for any other aircraft HullPackOf would read the new B-17's pack, tc.Speed.HullAsked)
	const AirHull::FPackRef Pack = Near ? HullPackOf(Made) : AirHull::FPackRef();
	if (!Near || !Pack.IsValid())
	{
		return;
	}
	const AirHull::FFrame Frame{ Near->Middle, UnitsPerMetre };
	std::vector<AirHullPack::V3> Corners;
	Pack->Skin.Around(Frame.PlaceBack(At), Reach, Corners);
	for (const AirHullPack::V3& Corner : Corners)
	{
		Into.Add(Frame.Place(Corner));
	}
}

void AAirBattle::HullLightSet(double UnderScale)
{
	// What her glass mirrors and the sun's glint in it, GlassLightSet's sums on her own ink: her panes are see-through with
	// the row flyGlass off too.
	// (and every other painted aircraft's, which share the one: AirBattleSkins.inl)
	UMaterialInstanceDynamic* const Panes[] = { State.IsValid() && State->B17NewOn == 1 && HullInks.Num() == AirParts::HullInksAll ? HullInks[AirParts::HullGlass].Get() : nullptr, SkinPane.Get() };
	if (!State.IsValid() || (!Panes[0] && !Panes[1]))
	{
		return;
	}
	const bool bNight = State->Board.bNight;
	const bool bOverLand = State->Board.Painted();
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
	for (UMaterialInstanceDynamic* Pane : Panes)
	{
		if (Pane)
		{
			Pane->SetVectorParameterValue(TEXT("GlassSky"), SkyNow);
			Pane->SetVectorParameterValue(TEXT("GlassBelow"), BelowNow);
			Pane->SetVectorParameterValue(TEXT("GlassSun"), SunNow);
		}
	}
}

// The row "flyTornOff" (AIR-SCENE.md item 123; Brian, 23 December 2026: "remember i want it to feel like a movie and realistic
// with engines being show out an bombers being slowed"): a B-17 whose wing or tail the flight core tears away
// (PlaneOut::Gone) is drawn from there without it, her torn end showing, and the piece that falls (Thing::Part) is that wing
// or tail of hers, in her own paint and marks, in place of a board. One of hers broken up or blown apart falls the same way.
// And a dead engine is burnt, its soot and oil streaked back over her wing as long as it has been building.
// Battle/AirHullTear.h cuts her, once a battle, under the opening's black. Off: nothing of this is made or asked.
// (Item 166: she is cut and her pieces filled on a thread of its own from the moment the battle opens, HullTearBegin, and only
// the engine's own part of each mesh is left for the game's thread, when all else is made.)

void AAirBattle::HullTearBegin()
{
	if (!State || State->TornOffOn != 1 || State->B17NewOn != 1 || HullTornMeshes.Num() > 0 || HullTearing.IsValid())
	{
		return;
	}
	FString Why;
	const AirHull::FPackRef Pack = AirHull::Read(Why);
	if (Pack.IsValid())
	{
		HullTearing = AirHull::TearAside(Pack, AirHull::FFrame{ FVector::ZeroVector, UnitsPerMetre });
	}
}

void AAirBattle::HullTearReady()
{
	if (!State || State->TornOffOn != 1 || HullMeshes.Num() == 0 || HullTornMeshes.Num() > 0)
	{
		return;
	}
	const double Began = FPlatformTime::Seconds();
	HullTearBegin(); // (begun as the battle opened; here only where it was not)
	const TSharedPtr<AirHull::FTearing, ESPMode::ThreadSafe> Tearing = HullTearing;
	HullTearing.Reset();
	if (Tearing.IsValid())
	{
		Tearing->Done.Wait();
	}
	if (!Tearing.IsValid() || !Tearing->Torn.IsValid())
	{
		State->TornOffOn = 0;
		return;
	}
	const double Cut = FPlatformTime::Seconds();
	const AirHull::FFrame Frame{ FVector::ZeroVector, UnitsPerMetre };
	const TArray<UMaterialInterface*> Inks = { HullInks[AirParts::HullSkin].Get(), HullInks[AirParts::HullSkin + 1].Get(), HullInks[AirParts::HullGlass].Get() };
	for (int32 K = 0; K < Tearing->Pieces.Num(); ++K)
	{
		UStaticMesh* Made = AirHull::FilledMeshOf(this, *Tearing->Pieces[K], Inks, HullMeshes[0].Get());
		if (!Made)
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: wings and tails that tear off: on, but the new B-17's part %d could not be made, so she falls whole as before."), K);
			HullTornMeshes.Reset();
			State->TornOffOn = 0;
			return;
		}
		HullTornMeshes.Add(Made);
	}
	HullHearts.Reset();
	for (int32 Mask = 0; Mask <= AirHullTear::AllParts; ++Mask)
	{
		HullHearts.Add(Frame.Place(AirHullTear::Heart(*Tearing->Torn, Mask)));
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: wings and tails that tear off: on (the Battle rules card, or -TheaterAirTornOff): the new B-17 in %d parts and %d torn ends, cut and filled in %.0f ms on a thread, waited for %.0f ms, their meshes made in %.0f ms."),
		static_cast<int32>(AirHullTear::Parts), static_cast<int32>(AirHullTear::Breaks) * 2, Tearing->Ms, 1000.0 * (Cut - Began), 1000.0 * (FPlatformTime::Seconds() - Cut));
}

bool AAirBattle::HullTorn(const FPlaneMade& Made, const AirShow::PlaneOut& P) const
{
	return State && State->TornOffOn == 1 && P.Gone != 0 && HullTornMeshes.Num() > 0 && AirParts::HullShapeOf(Made.Shape) != nullptr;
}

void AAirBattle::HullHangTorn(USceneComponent* To, int32 Key, const FVector& Middle, bool bShadow, int32 Mask, TArray<TWeakObjectPtr<UStaticMeshComponent>>& Into)
{
	for (int32 K = 0; K < AirHullTear::Parts; ++K)
	{
		if ((Mask >> K & 1) != 0)
		{
			Into.Add(HullHung(To, HullTornMeshes[K], Key, Middle, bShadow));
		}
	}
	for (int32 B = 0; B < AirHullTear::Breaks; ++B)
	{
		if (const int32 Side = AirHullTear::OpenOn(B, Mask); Side != 0)
		{
			Into.Add(HullHung(To, HullTornMeshes[AirHullTear::Parts + B * 2 + Side - 1], Key, Middle, bShadow));
		}
	}
}

void AAirBattle::HullTear(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const FVector& Middle, int32 Key, int32 Gone)
{
	// Her whole meshes put by for those of the parts left to her, the paint over her for the same paint on those.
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
	HullHangTorn(Mesh, Key, Middle, Made.bShadow, AirHullTear::AllParts & ~Gone, Made.HullParts);
	const AirHull::FFrame Frame{ Middle, UnitsPerMetre };
	const auto IsGone = [Gone, &Frame](const FVector& At) { return (Gone >> AirHullTear::PartOf(Frame.PlaceBack(At)) & 1) != 0; };
	// (an engine's soot goes with its wing, its stage kept for the piece; its airscrew too)
	for (int32 Engine = 1; Engine <= 4; ++Engine)
	{
		if (TWeakObjectPtr<UStaticMeshComponent>& Black = Made.HullSoot[Engine - 1]; (Gone >> AirHullTear::PartOfEngine(Engine) & 1) != 0 && Black.IsValid())
		{
			Black->DestroyComponent();
			Black.Reset();
		}
	}
	for (int32 K = Made.Discs.Num() - 1; K >= 0; --K)
	{
		UProceduralMeshComponent* Screw = Made.Discs[K].Get();
		if (!Screw || !IsGone(Screw->GetRelativeLocation()))
		{
			continue;
		}
		Screw->SetVisibility(false);
		Made.HullLoose.Add(Screw);
		if (Made.DiscEngine.Num() == Made.Discs.Num() && Made.DiscStill.Num() == Made.Discs.Num())
		{
			Made.DiscEngine.RemoveAt(K);
			Made.DiscStill.RemoveAt(K);
		}
		Made.Discs.RemoveAt(K);
	}
	// (and the holes shot in it)
	const int32 Holes = Made.Marks.Num();
	LiftMarks(Made);
	Made.Marks.RemoveAll([&IsGone](const FPlaneMade::FMark& Mark) { return IsGone(Mark.At); });
	if (Made.Marks.Num() != Holes)
	{
		Made.StrikeSkinLaid = -1;
		if (Made.Marks.Num() == 0 && Made.StrikeSkin.IsValid())
		{
			Made.StrikeSkin->DestroyComponent();
			Made.StrikeSkin.Reset();
			Made.StrikeSkinLaid = 0;
			Made.StrikeSkinShape = -1;
		}
	}
	Made.HullGone = Gone;
	UE_LOG(LogTheater, Display, TEXT("Air battle: wings and tails that tear off: bomber %d has lost parts %02x; %d meshes left on her."), Key, Gone, Made.HullParts.Num());
}

bool AAirBattle::HullCutReady(const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>& Laying, int32 Mask)
{
	if (!Laying.IsValid() || !Laying->bMade || !Laying->Cut.IsValid() || HullMeshes.Num() == 0)
	{
		return true; // (nothing over her to cut)
	}
	TSharedPtr<AirHull::FCutting, ESPMode::ThreadSafe>& Cutting = Laying->Cuttings.FindOrAdd(Mask);
	if (!Cutting.IsValid())
	{
		Cutting = AirHull::CutAside(Laying, Mask, UnitsPerMetre);
	}
	// (as many a frame as four milliseconds hold)
	if (!Cutting->bMade && Cutting->Done.IsReady() && HullCutMs < 4.0)
	{
		const double Began = FPlatformTime::Seconds();
		Cutting->bMade = true;
		const TArray<UMaterialInterface*> Inks = { HullInks[AirParts::HullPainted].Get(), HullInks[AirParts::HullPainted + 1].Get() };
		if (UStaticMesh* Made = AirHull::InkMeshOf(this, Cutting->Filled.Get(), Inks, HullMeshes[0].Get()))
		{
			HullInkMeshes.Add(Made);
			Cutting->Mesh = Made;
		}
		Cutting->Filled.Reset();
		HullCutMs += 1000.0 * (FPlatformTime::Seconds() - Began);
	}
	return Cutting->bMade;
}

UStaticMesh* AAirBattle::HullCut(const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>& Laying, int32 Mask)
{
	if (!HullCutReady(Laying, Mask) || !Laying.IsValid())
	{
		return nullptr;
	}
	const TSharedPtr<AirHull::FCutting, ESPMode::ThreadSafe>* Has = Laying->Cuttings.Find(Mask);
	return Has ? (*Has)->Mesh.Get() : nullptr;
}

bool AAirBattle::HullTearCut(int32 Key, const FHullTear& Tear)
{
	// (what is left of her and what leaves her, in her shape's paint and in her own: all four begun at once)
	bool bAll = true;
	const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>* const Shapes = HullLayings.Find(Tear.Shape);
	const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>* const Own = HullOwns.Find(Key);
	for (const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>* const Laying : { Shapes, Own })
	{
		for (const int32 Mask : { AirHullTear::AllParts & ~Tear.Gone, Tear.Gone & ~Tear.Was })
		{
			bAll = (!Laying || Mask == 0 || HullCutReady(*Laying, Mask)) && bAll;
		}
	}
	return bAll;
}

bool AAirBattle::HullMayTear(const FPlaneMade& Made, int32 Key, int32 Gone)
{
	// Her paint has to be cut where she tears before she can be drawn torn, or her stars would blink off. That is done on
	// threads, two or three frames long, and until then she is drawn as she was and the part that leaves her with her
	// (HullPiece): on the game's thread it held the whole picture for 57 ms, 246 at the most (the Mac's logs of 23 and 24
	// December 2026). Aircraft that tear in the same frame, two that have met, wait for one another (HullTearsTick, the next
	// frame at the soonest).
	FHullTear& Tear = HullTears.FindOrAdd(Key);
	if (Tear.Gone != Gone || Tear.Shape != Made.Shape)
	{
		Tear = FHullTear{ Made.Shape, Gone, Made.HullGone, HullFrame, HullFrame, false };
		HullTearCut(Key, Tear);
	}
	Tear.Asked = HullFrame;
	if (!Tear.bReady)
	{
		return false;
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: wings and tails that tear off: the paint over bomber %d cut for parts %02x in %d frames."), Key, Gone, static_cast<int32>(HullFrame - Tear.From));
	HullTears.Remove(Key);
	return true;
}

void AAirBattle::HullTearsTick()
{
	HullCutMs = 0.0;
	for (auto Tear = HullTears.CreateIterator(); Tear; ++Tear)
	{
		if (Tear.Value().Asked + 1 < HullFrame)
		{
			Tear.RemoveCurrent(); // (no longer asked for: gone altogether, or a battle sought back)
		}
	}
	TSet<uint64> Waited; // (the frames whose tears are not all cut)
	for (const TPair<int32, FHullTear>& Tear : HullTears)
	{
		constexpr uint64 Longest = 8; // (frames: after it she tears as she is, her paint as soon as it is cut)
		if (!HullTearCut(Tear.Key, Tear.Value) && HullFrame - Tear.Value.From < Longest)
		{
			Waited.Add(Tear.Value.From);
		}
	}
	for (TPair<int32, FHullTear>& Tear : HullTears)
	{
		Tear.Value.bReady = !Waited.Contains(Tear.Value.From);
	}
}

UStaticMesh* AAirBattle::HullSootOf(int32 Engine, int32 Sooted)
{
	TSharedPtr<AirHull::FSooting, ESPMode::ThreadSafe>& Sooting = HullSoots.FindOrAdd(Engine * 8 + Sooted);
	if (!Sooting.IsValid())
	{
		FString Why;
		Sooting = AirHull::LaySoot(AirHull::Read(Why), Engine, Sooted, AirHull::FFrame{ FVector::ZeroVector, UnitsPerMetre });
	}
	if (!Sooting->bMade && Sooting->Done.IsReady() && HullSootFrame != HullFrame)
	{
		// (one a frame)
		HullSootFrame = HullFrame;
		Sooting->bMade = true;
		const double Began = FPlatformTime::Seconds();
		const TArray<UMaterialInterface*> Inks = { HullInks[AirParts::HullSkin].Get(), HullInks[AirParts::HullSkin + 1].Get() };
		if (UStaticMesh* Made = Sooting->Filled.IsValid() ? AirHull::FilledMeshOf(this, *Sooting->Filled, Inks, HullMeshes[0].Get()) : nullptr)
		{
			HullSootMeshes.Add(Made);
			Sooting->Mesh = Made;
		}
		UE_LOG(LogTheater, Display, TEXT("Air battle: the soot behind the new B-17's engine %d, stage %d: %.0f ms on a thread, its mesh %.1f ms."), Engine, Sooted, Sooting->Ms, 1000.0 * (FPlatformTime::Seconds() - Began));
		Sooting->Filled.Reset();
	}
	return Sooting->Mesh.Get();
}

bool AAirBattle::HullPiece(const AirShow::Thing& T, const FVector& At)
{
	if (!State || State->TornOffOn != 1 || T.Part == 0 || HullTornMeshes.Num() == 0)
	{
		return false;
	}
	// (a wreck may let go of a second piece under the first one's number: its wing, and later the rest of it)
	const int32 Named = T.Key * 16 + T.Part;
	FHullPiece* Piece = HullPieces.Find(Named);
	if (!Piece)
	{
		constexpr int32 MostPieces = 48;
		const int32 Of = T.Key / 8;
		FPlaneMade* Made = PlaneMade.Find(Of);
		const AirParts::FShape* Near = Made ? AirParts::HullShapeOf(Made->Shape) : nullptr;
		if (!Near || HullPieces.Num() >= MostPieces)
		{
			return false;
		}
		if (const FHullTear* const Tear = HullTears.Find(Of); Tear && Tear->Asked == HullFrame)
		{
			return true; // (still drawn on her, HullMayTear: it leaves her from where she is once she is drawn without it)
		}
		int32 Mask = AirHullTear::Lost((T.Part & AirShow::PartPort) != 0, (T.Part & AirShow::PartStarboard) != 0, (T.Part & AirShow::PartTail) != 0, T.PartAt);
		if ((T.Part & AirShow::PartBody) != 0)
		{
			// (her fuselage, and what of her wings is not said to be off it)
			Mask |= 1 << AirHullTear::Middle;
		}
		for (const TPair<int32, FHullPiece>& Other : HullPieces)
		{
			Mask &= Other.Value.Of == Of ? ~Other.Value.Mask : ~0;
		}
		if (Mask == 0)
		{
			return false;
		}
		Piece = &HullPieces.Add(Named);
		Piece->Of = Of;
		Piece->Mask = Mask;
		Piece->Shape = Made->Shape;
		Piece->Heart = HullHearts[Mask] - Near->Middle;
		// (from where that part of her was, as she stood, so that it leaves her where it was on her; one first seen well
		// after it parted goes from the piece's own place)
		Piece->Stood = Made->Was.GetRotation();
		Piece->Off = Made->Was.TransformPosition(Piece->Heart) - At;
		if (Piece->Off.Size() > 25.0 * UnitsPerMetre)
		{
			Piece->Off = FVector::ZeroVector;
		}
		USceneComponent* Carrier = NewObject<USceneComponent>(this, MakeUniqueObjectName(this, USceneComponent::StaticClass(), TEXT("AirHullPiece")));
		Carrier->SetupAttachment(GetRootComponent());
		Carrier->SetMobility(EComponentMobility::Movable);
		Carrier->SetUsingAbsoluteLocation(true);
		Carrier->SetUsingAbsoluteRotation(true);
		Carrier->SetUsingAbsoluteScale(true);
		Carrier->SetWorldLocationAndRotation(Made->Was.GetLocation(), Piece->Stood);
		Carrier->RegisterComponent();
		Piece->Root = Carrier;
		HullHangTorn(Carrier, Of, Near->Middle, Made->bShadow, Mask, Piece->Hung);
		for (int32 Engine = 1; Engine <= 4; ++Engine)
		{
			UStaticMesh* Black = (Mask >> AirHullTear::PartOfEngine(Engine) & 1) != 0 && Made->HullSootAt[Engine - 1] > 0 ? HullSootOf(Engine, Made->HullSootAt[Engine - 1]) : nullptr;
			if (Black)
			{
				Piece->Hung.Add(HullHung(Carrier, Black, Of, Near->Middle, false));
			}
		}
		// Its airscrews with it, standing still: those that went with a wing (HullTear), or that were still turning on one
		// blown apart.
		const AirHull::FFrame Frame{ Near->Middle, UnitsPerMetre };
		for (TArray<TWeakObjectPtr<UProceduralMeshComponent>>* From : { &Made->HullLoose, &Made->Discs })
		{
			for (int32 K = From->Num() - 1; K >= 0; --K)
			{
				UProceduralMeshComponent* Screw = (*From)[K].Get();
				if (!Screw || (Mask >> AirHullTear::PartOf(Frame.PlaceBack(Screw->GetRelativeLocation())) & 1) == 0)
				{
					continue;
				}
				Screw->AttachToComponent(Carrier, FAttachmentTransformRules::KeepRelativeTransform);
				if (Screw->GetNumSections() > 1)
				{
					Screw->SetMeshSectionVisible(0, false);
					Screw->SetMeshSectionVisible(1, true);
				}
				Screw->SetVisibility(true);
				Piece->Screws.Add(Screw);
				if (From == &Made->Discs && Made->DiscEngine.Num() == From->Num() && Made->DiscStill.Num() == From->Num())
				{
					Made->DiscEngine.RemoveAt(K);
					Made->DiscStill.RemoveAt(K);
				}
				From->RemoveAt(K);
			}
		}
		// (hers no more: shown again after this, a battle sought back, she is made again whole)
		Made->HullGone |= Mask;
	}
	USceneComponent* Carrier = Piece->Root.Get();
	const AirParts::FShape* Near = AirParts::HullShapeOf(Piece->Shape);
	if (!Carrier || !Near)
	{
		return false;
	}
	Piece->Drawn = HullFrame;
	// (its paint, as soon as it is cut)
	if (!Piece->Ink.IsValid())
	{
		const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>* Laying = HullLayings.Find(Piece->Shape);
		Piece->Ink = Laying ? HullOver(HullCut(*Laying, Piece->Mask), Carrier, Piece->Of, Near->Middle) : nullptr;
	}
	if (!Piece->OwnInk.IsValid())
	{
		const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>* Own = HullOwns.Find(Piece->Of);
		Piece->OwnInk = Own ? HullOver(HullCut(*Own, Piece->Mask), Carrier, Piece->Of, Near->Middle) : nullptr;
	}
	// How it has turned since it parted, about the way she stood, and its weight on the piece's path.
	const AirHullTear::Swing Turned = AirHullTear::SwingOf(Piece->Mask, T.Flutter > 0.0, T.Spin, T.Age);
	const FQuat HalfRound = FRotator(0.0, 180.0, 0.0).Quaternion();
	const FQuat Now = FQuat(FVector::UpVector, Turned.Round) * Piece->Stood * HalfRound.Inverse()
		* FRotator(FMath::RadiansToDegrees(Turned.Over), 0.0, FMath::RadiansToDegrees(Turned.Roll)).Quaternion() * HalfRound;
	Carrier->SetWorldLocationAndRotation(At + Piece->Off - Now.RotateVector(Piece->Heart), Now);
	return true;
}

void AAirBattle::HullPieceDrop(FHullPiece& Piece)
{
	for (const TWeakObjectPtr<UStaticMeshComponent>& Part : Piece.Hung)
	{
		if (Part.IsValid())
		{
			Part->DestroyComponent();
		}
	}
	for (const TWeakObjectPtr<UProceduralMeshComponent>& Screw : Piece.Screws)
	{
		if (Screw.IsValid())
		{
			Screw->DestroyComponent();
		}
	}
	for (const TWeakObjectPtr<UStaticMeshComponent>& Ink : { Piece.Ink, Piece.OwnInk })
	{
		if (Ink.IsValid())
		{
			Ink->DestroyComponent();
		}
	}
	if (Piece.Root.IsValid())
	{
		Piece.Root->DestroyComponent();
	}
}

void AAirBattle::HullPiecesTick()
{
	++HullFrame;
	HullTearsTick();
	for (auto Piece = HullPieces.CreateIterator(); Piece; ++Piece)
	{
		if (Piece.Value().Drawn + 1 < HullFrame)
		{
			HullPieceDrop(Piece.Value());
			Piece.RemoveCurrent();
		}
	}
}
