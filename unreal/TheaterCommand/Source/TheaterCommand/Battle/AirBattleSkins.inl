// Painted sheets and clear glass for any aircraft but the new B-17 (AIR-SCENE.md item 120, "Any other aircraft"; Brian, 23
// December 2026: "make sure all the planes have the same level of detail and glass cockpits"). Included by AirBattle.cpp alone,
// after AirBattleHull.inl, whose meshes, laid paint, turning guns, bay doors, strikes and glass's light these are drawn by.
//
// A type is painted when its pack and its sheets are in the build (Battle/AirHullKinds.h) and the battle has them on
// (State->PlaneSkinsOn). Then its near shape, still what every rule, mark, gun and strike reads, is never itself drawn: the
// pack's meshes are hung in its place, one set a type for all of it in the battle, in the inks of its nation, each aircraft in
// the look of her own share of the dirt, and with a number of her own where the type's stands (item 138). Its far shape and its
// copies are as they were, the type's number on them. What only the new B-17 has (a letter, a serial and raids of her own, wings
// and tails that tear off, soot meshes) is hers alone and not here.
//
// The sheets are big, so a type's are asked for when the battle first makes a shape of it (WarmShapes, under the opening's
// black) and let go with the battle: a raid holds its own types' and no others. A type with anything missing, or whose pack was
// made from another version of its model file, says so once and flies in its plain paint. Off, SkinFor answers no before it
// looks at anything, and nothing else here does anything.

#pragma once

#include "Battle/AirHullKinds.h"
#include "Engine/Texture2D.h"

/** A painted type: its file's name, its pack, its finish, its first nation's inks (HullInks' four places), its parts' meshes
 * and each one's group in its pack, and whether those have been made. */
struct AAirBattle::FSkinKind
{
	FString Kind;
	AirHull::FPackRef Pack;
	AirHull::FLook Look;
	TArray<UMaterialInstanceDynamic*> Inks;
	TArray<UStaticMesh*> Meshes;
	TArray<FString> Names;
	bool bTried = false;
};

void AAirBattle::PlaneSkinsRead()
{
	SkinKinds.Reset();
	SkinSets.Reset();
	SkinLayings.Reset();
	SkinLaidOn.Reset();
	SkinKept.Reset();
	SkinPane = nullptr;
	if (!State)
	{
		return;
	}
	State->PlaneSkinned.clear();
	State->PlaneSkinsOn = FLandLive::RuleNow(TEXT("flyPlaneSkins")) ? 1 : 0;
	if (State->PlaneSkinsOn != 1)
	{
		return;
	}
	// (the materials her sheets are worn on, all of them or none: they are the new B-17's)
	if (!HullInkOf(TEXT("M_AirHull"), TEXT("HullEdition"), AirHull::Edition) || !HullInkOf(TEXT("M_AirHullInk"), TEXT("HullEdition"), AirHull::Edition))
	{
		State->PlaneSkinsOn = 0;
		UE_LOG(LogTheater, Warning, TEXT("Air battle: painted aircraft: on, but M_AirHull or M_AirHullInk is missing or older than this build (run TC_REBUILD=M_AirHull,M_AirHullInk Tools/build_content.sh with the editor closed): every aircraft in its plain paint."));
		return;
	}
	SkinPane = HullPaneOf();
	if (!SkinPane)
	{
		State->PlaneSkinsOn = 0;
		UE_LOG(LogTheater, Warning, TEXT("Air battle: painted aircraft: on, but M_AirGlass is missing or older than this build (run TC_REBUILD=M_AirGlass Tools/build_content.sh with the editor closed): every aircraft in its plain paint."));
		return;
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: painted aircraft: on (the Battle rules card's Painted aircraft, or -TheaterAirPlaneSkins): each type with its sheets in the build wears them close to."));
}

TSharedPtr<AAirBattle::FSkinKind> AAirBattle::SkinKindFor(const FString& Kind)
{
	if (const TSharedPtr<FSkinKind>* Had = SkinKinds.Find(Kind))
	{
		return *Had;
	}
	TSharedPtr<FSkinKind>& Kept = SkinKinds.Add(Kind);
	if (!FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Models/Hull") / (Kind + TEXT(".hull"))))
	{
		return nullptr; // (not painted yet: its plain paint, and nothing to say)
	}
	const auto Refuse = [&Kind](const FString& Why)
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: painted aircraft: %s: %s, so it flies in its plain paint."), *Kind, *Why);
		return TSharedPtr<FSkinKind>();
	};
	FString Why;
	TSharedPtr<FSkinKind> Fresh = MakeShared<FSkinKind>();
	Fresh->Kind = Kind;
	Fresh->Pack = AirHull::ReadKind(Kind, Why);
	if (!Fresh->Pack.IsValid())
	{
		return Refuse(Why);
	}
	if (!Fresh->Pack->Hull.Find("body"))
	{
		return Refuse(TEXT("its pack has no part named body"));
	}
	// (its marks are told from its own points by how many it has, so a pack of another version of its file is no use)
	FString Text;
	const FString File = FPaths::ProjectContentDir() / TEXT("Models") / (Kind + TEXT(".json"));
	const size_t Points = FFileHelper::LoadFileToString(Text, *File) ? AirScrew::NearPaints(std::string(TCHAR_TO_UTF8(*Text))).size() : 0;
	if (Points == 0 || Points != Fresh->Pack->Hull.NearPoints)
	{
		return Refuse(FString::Printf(TEXT("its pack was made from a model file of %d points close to and today's has %d (make the pack again)"), static_cast<int32>(Fresh->Pack->Hull.NearPoints), static_cast<int32>(Points)));
	}
	const AirHullKinds::Finish Skin = AirHullKinds::FinishOf(TCHAR_TO_UTF8(*Kind));
	Fresh->Look.Floor = Skin.Floor;
	Fresh->Look.Spec = Skin.Spec;
	Fresh->Look.Tone = Skin.Tone;
	Fresh->Look.Marks = Skin.Marks;
	Fresh->Look.Through = Skin.Through;
	// (-TheaterAirSkinLook=floor,spec,tone,marks,through tries another finish on every painted type of a run, an empty one
	// left as it is: development only)
	FString LookAsked;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirSkinLook="), LookAsked, false))
	{
		TArray<FString> Given;
		LookAsked.ParseIntoArray(Given, TEXT(","), false);
		float* const Numbers[] = { &Fresh->Look.Floor, &Fresh->Look.Spec, &Fresh->Look.Tone, &Fresh->Look.Marks, &Fresh->Look.Through };
		for (int32 N = 0; N < FMath::Min(Given.Num(), static_cast<int32>(UE_ARRAY_COUNT(Numbers))); ++N)
		{
			if (!Given[N].IsEmpty())
			{
				*Numbers[N] = FMath::Clamp(FCString::Atof(*Given[N]), 0.0f, N < 2 ? 1.0f : 2.0f);
			}
		}
	}
	Kept = Fresh;
	return Fresh;
}

TSharedPtr<AAirBattle::FSkinSet> AAirBattle::SkinFor(const FString& Name)
{
	FString Kind, Whose;
	if (!State || State->PlaneSkinsOn != 1 || !Name.Split(TEXT(":"), &Kind, &Whose) || !AirHullKinds::MayWear(TCHAR_TO_UTF8(*Kind)))
	{
		return nullptr;
	}
	if (const TSharedPtr<FSkinSet>* Had = SkinSets.Find(Name))
	{
		return *Had;
	}
	const double Began = FPlatformTime::Seconds();
	const TSharedPtr<FSkinKind> Of = SkinKindFor(Kind);
	if (!Of.IsValid())
	{
		SkinSets.Add(Name, TSharedPtr<FSkinSet>());
		return nullptr;
	}
	const auto SheetOf = [&Kind](const char* Sheet, const char* What, const FString& Nation) -> UTexture2D*
	{
		const FString Asset = AirParts::Wide(AirHullKinds::SheetName(TCHAR_TO_UTF8(*Kind), Sheet, What, TCHAR_TO_UTF8(*Nation)));
		return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Textures/Air/%s.%s"), *Asset, *Asset), nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	const TCHAR* const Whats[] = { TEXT("Colour"), TEXT("Normal"), TEXT("Finish") };
	UTexture2D* Sheets[2][3] = {};
	bool bOwnColours = false;
	for (int32 Sheet = 0; Sheet < 2; ++Sheet)
	{
		const char* const Letter = Sheet == 0 ? "A" : "B";
		Sheets[Sheet][0] = SheetOf(Letter, "Colour", Whose);
		bOwnColours = bOwnColours || Sheets[Sheet][0] != nullptr;
		Sheets[Sheet][0] = Sheets[Sheet][0] ? Sheets[Sheet][0] : SheetOf(Letter, "Colour", FString());
		Sheets[Sheet][1] = SheetOf(Letter, "Normal", FString());
		Sheets[Sheet][2] = SheetOf(Letter, "Finish", FString());
	}
	// (a type of one sheet: what its pack has on a second one is read off the first)
	const bool bTwoSheets = Sheets[1][0] && Sheets[1][1] && Sheets[1][2];
	for (int32 K = 0; K < 3; ++K)
	{
		Sheets[1][K] = bTwoSheets ? Sheets[1][K] : Sheets[0][K];
		if (!Sheets[0][K])
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: painted aircraft: %s: its sheet T_%s_A_%s is not in /Game/Campaign/Textures/Air (run TC_REBUILD=M_AirHull Tools/build_content.sh with the editor closed), so it flies in its plain paint."), *Name, *Kind, Whats[K]);
			SkinSets.Add(Name, TSharedPtr<FSkinSet>());
			return nullptr;
		}
	}
	TSharedPtr<FSkinSet> Set = MakeShared<FSkinSet>();
	Set->Of = Of;
	Set->bTwoSheets = bTwoSheets;
	AirHull::FLook Laid = Of->Look;
	Laid.Floor = FMath::Max(Laid.Floor, AirHullKinds::Paint.Floor);
	Laid.Spec = FMath::Min(Laid.Spec, AirHullKinds::Paint.Spec);
	for (int32 K = 0; K < AirParts::HullGlass; ++K)
	{
		UMaterialInstanceDynamic* Ink = HullInkOf(K < AirParts::HullPainted ? TEXT("M_AirHull") : TEXT("M_AirHullInk"), TEXT("HullEdition"), AirHull::Edition);
		if (!Ink)
		{
			SkinSets.Add(Name, TSharedPtr<FSkinSet>()); // (PlaneSkinsRead found it as the battle began, and says so if not)
			return nullptr;
		}
		for (int32 What = 0; What < 3; ++What)
		{
			Ink->SetTextureParameterValue(Whats[What], Sheets[K % 2][What]);
		}
		// (what is laid over it is paint, whatever is under it: as flat as paint where the skin is bare metal, and worn by the
		// sheet's dirt and not by its colours, whose camouflage would show through a star: M_AirHullInk's "InkPlain")
		HullFinish(*Ink, K < AirParts::HullPainted, K < AirParts::HullPainted ? Of->Look : Laid);
		// (one of the small countries' aircraft, the row ownmachines: her type's one coat turned toward her country's paint, and
		// the marks laid over it left as they are. White, and nothing changed, for every other)
		if (K < AirParts::HullPainted && !bOwnColours)
		{
			Ink->SetVectorParameterValue(TEXT("HullTint"), FMiniatureMesh::OwnTint(Kind, Whose));
		}
		if (K >= AirParts::HullPainted)
		{
			Ink->SetScalarParameterValue(TEXT("InkPlain"), 1.0f);
		}
		SkinKept.Add(Ink);
		Set->Inks.Add(Ink);
	}
	// (each share of the dirt in the look that goes with it, as HullReady makes the new B-17's dozen)
	const AirHullPack::Group* Body = Of->Pack->Hull.Find("body");
	const double Runs = AirHullKinds::RunsOf(AirHullKinds::HalfOf(Body->Low, Body->High));
	for (int32 Share = 0; Share < AirGrit::OwnMany; ++Share)
	{
		for (int32 K = 0; K < AirParts::HullGlass; ++K)
		{
			UMaterialInstanceDynamic* Shade = HullShade(*Set->Inks[K], K < AirParts::HullPainted, Of->Look, AirHullKinds::DirtOf(Share));
			if (K < AirParts::HullPainted)
			{
				Shade->SetScalarParameterValue(TEXT("HullRuns"), static_cast<float>(Runs));
			}
			SkinKept.Add(Shade);
			Set->Worn.Add(Shade);
		}
	}
	if (Of->Inks.Num() == 0)
	{
		Of->Inks = Set->Inks; // (its meshes are made in the first nation's; SkinDirty puts each aircraft in her own)
	}
	SkinSets.Add(Name, Set);
	State->PlaneSkinned.insert(std::string(TCHAR_TO_UTF8(*Kind)));
	// (the day's light on inks made after it was last set: the way to the sun now, the sky's and its glass's as next told)
	SheenSunOn(Set->Inks);
	SheenSunOn(Set->Worn);
	FillSkyWas = FLinearColor(-1.0f, -1.0f, -1.0f);
	HullSkyWas = FLinearColor(-1.0f, -1.0f, -1.0f);
	UE_LOG(LogTheater, Display, TEXT("Air battle: painted aircraft: %s wears %s of %d by %d, %s, no smoother than %.2f, tone %.2f; its pack and sheets read in %.0f ms."), *Name, bTwoSheets ? TEXT("two sheets") : TEXT("one sheet"),
		Sheets[0][0]->GetSizeX(), Sheets[0][0]->GetSizeY(), bOwnColours ? TEXT("in its nation's own colours") : TEXT("in the type's colours"), Of->Look.Floor, Of->Look.Tone, 1000.0 * (FPlatformTime::Seconds() - Began));
	return Set;
}

bool AAirBattle::SkinReady(FSkinKind& Of)
{
	if (Of.bTried || Of.Inks.Num() < AirParts::HullGlass || !SkinPane)
	{
		return Of.Meshes.Num() > 0;
	}
	Of.bTried = true;
	const double Began = FPlatformTime::Seconds();
	const AirHullPack::Group* Body = Of.Pack->Hull.Find("body");
	const TArray<TArray<const AirHullPack::Group*>> Parts = AirParts::HullPartsOf(Of.Pack->Hull, *Body, State->GunsTurnOn == 1, Of.Names);
	const AirHull::FFrame Frame{ FVector::ZeroVector, UnitsPerMetre };
	const TArray<UMaterialInterface*> Inks = { Of.Inks[AirParts::HullSkin], Of.Inks[AirParts::HullSkin + 1], SkinPane.Get() };
	const double Half = AirHullKinds::HalfOf(Body->Low, Body->High);
	for (const TArray<const AirHullPack::Group*>& Part : Parts)
	{
		UStaticMesh* Made = AirHull::MeshOf(this, Part, Frame, Inks, nullptr, Half);
		if (!Made)
		{
			UE_LOG(LogTheater, Warning, TEXT("Air battle: painted aircraft: %s: its part %s could not be made, so close to it is drawn by its model file's plain shape."), *Of.Kind, *Of.Names[Of.Meshes.Num()]);
			Of.Meshes.Reset();
			Of.Names.Reset();
			return false;
		}
		SkinKept.Add(Made);
		Of.Meshes.Add(Made);
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: painted aircraft: %s: its %d meshes made in %.0f ms."), *Of.Kind, Of.Meshes.Num(), 1000.0 * (FPlatformTime::Seconds() - Began));
	return true;
}

void AAirBattle::SkinsReady()
{
	for (const TPair<FString, TSharedPtr<FSkinKind>>& Each : SkinKinds)
	{
		if (Each.Value.IsValid())
		{
			SkinReady(*Each.Value);
		}
	}
}

bool AAirBattle::SkinWorn(const FString& Shape) const
{
	return AirParts::SkinShapeOf(Shape) != nullptr;
}

void AAirBattle::SkinPaint(const FString& Shape)
{
	const AirParts::FShape* Near = State && State->PlaneSkinsOn == 1 ? AirParts::SkinShapeOf(Shape) : nullptr;
	const TSharedPtr<FSkinSet> Set = Near ? SkinFor(Near->Skin) : nullptr;
	if (!Set.IsValid())
	{
		return;
	}
	const FString Key = AirParts::Wide(AirHullKinds::LaidKey(AirParts::Narrow(Shape)));
	if (SkinLayings.Contains(Key))
	{
		return;
	}
	const AirHull::FPackRef& Pack = Set->Of->Pack;
	AirHull::FPaint Earned, Marks;
	// (the type's number is not among them: each of them has her own, SkinNumber)
	AirParts::HullPaintOf(*Near, static_cast<int32>(Pack->Hull.NearPoints), Earned, Marks, false);
	SkinLayings.Add(Key, AirHull::Lay(Pack, AirHull::FFrame{ Near->Middle, UnitsPerMetre }, MoveTemp(Earned), MoveTemp(Marks), false));
	SkinLaidOn.Add(Key, Set);
}

void AAirBattle::SkinTick()
{
	for (TPair<FString, TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>>& Pair : SkinLayings)
	{
		AirHull::FLaying& Laying = *Pair.Value;
		const TSharedPtr<FSkinSet>* Set = Laying.bMade || !Laying.Done.IsReady() ? nullptr : SkinLaidOn.Find(Pair.Key);
		if (!Set || !Set->IsValid() || !SkinReady(*(*Set)->Of))
		{
			continue;
		}
		// (one a frame, as HullTick's)
		Laying.bMade = true;
		const double Began = FPlatformTime::Seconds();
		const TArray<UMaterialInterface*> Inks = { (*Set)->Of->Inks[AirParts::HullPainted], (*Set)->Of->Inks[AirParts::HullPainted + 1] };
		if (UStaticMesh* Made = AirHull::InkMeshOf(this, Laying.Filled.Get(), Inks, (*Set)->Of->Meshes[0]))
		{
			SkinKept.Add(Made);
			Laying.Mesh = Made;
		}
		UE_LOG(LogTheater, Display, TEXT("Air battle: painted aircraft: the paint of %s laid on its skin: %d triangles close to and %d from %.0f m, %.0f ms on a thread, its mesh %.0f ms."), *Pair.Key,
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
}

int32 AAirBattle::SkinShare(int32 Key) const
{
	// (her far shape's with the row flyPlaneGrit on, and one of all of them with it off)
	return AirGrit::OwnOf(Key, State && State->PlaneGritOn == 1 ? State->PlaneGritOwns : AirGrit::OwnMany);
}

void AAirBattle::SkinDirty(UStaticMeshComponent* Part, const FSkinSet& Set, int32 Key) const
{
	const int32 From = SkinShare(Key) * AirParts::HullGlass;
	for (int32 Slot = 0; Part && Set.Worn.IsValidIndex(From + AirParts::HullGlass - 1) && Slot < Part->GetNumMaterials(); ++Slot)
	{
		for (int32 K = 0; K < AirParts::HullGlass; ++K)
		{
			if (Part->GetMaterial(Slot) == Set.Of->Inks[K])
			{
				Part->SetMaterial(Slot, Set.Worn[From + K]);
				break;
			}
		}
	}
}

bool AAirBattle::SkinHang(int32 Key, UProceduralMeshComponent* Mesh, FPlaneMade& Made)
{
	const AirParts::FShape* Near = State && State->PlaneSkinsOn == 1 ? AirParts::SkinShapeOf(Made.Shape) : nullptr;
	const TSharedPtr<FSkinSet> Set = Near ? SkinFor(Near->Skin) : nullptr;
	if (!Set.IsValid() || !Mesh || !SkinReady(*Set->Of))
	{
		return false;
	}
	for (UStaticMesh* Each : Set->Of->Meshes)
	{
		UStaticMeshComponent* Part = HullHung(Mesh, Each, Key, Near->Middle, Made.bShadow);
		SkinDirty(Part, *Set, Key);
		Made.HullParts.Add(Part);
	}
	Made.Skin = Set;
	Made.HullGone = 0;
	return true;
}

void AAirBattle::SkinNumber(int32 Key, const FHullWant& Want)
{
	const AirParts::FShape* Near = AirParts::SkinShapeOf(Want.Painted);
	const TSharedPtr<FSkinSet> Set = Near ? SkinFor(Near->Skin) : nullptr;
	if (!Set.IsValid())
	{
		return;
	}
	AirHull::FPaint None, Number;
	AirParts::NumberPaintOf(*Near, AirHullKinds::NumberFor(Key), Number);
	HullOwns.Add(Key, AirHull::Lay(Set->Of->Pack, AirHull::FFrame{ Near->Middle, UnitsPerMetre }, MoveTemp(None), MoveTemp(Number), false, Want.Under));
	SkinOwns.Add(Key, Set);
	SkinOwnsAhead += Want.bAhead ? 1 : 0;
}

void AAirBattle::SkinAhead(const FPlaneMade& Made, const AirShow::PlaneOut& P, double Away)
{
	// (as HullAhead: after the opening, and never one that is going down)
	if (!State || State->PlaneSkinsOn != 1 || State->bWarming || LandPainting.IsValid() || HomePainting.IsValid() || SkinOwnsAhead >= AirParts::SkinOwnAheadMost
		|| P.bFalling || P.bOnGround || HullOwns.Contains(P.Key))
	{
		return;
	}
	if (const AirParts::FShape* Near = AirParts::SkinShapeOf(Made.Shape); Near && Near->Numbers.Num() > 0)
	{
		HullOwnWants.Add(P.Key, FHullWant{ P.Group, AirParts::NumberCoats(*Near), Away, true, Made.Shape });
	}
}

TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe> AAirBattle::SkinOwnOf(const FPlaneMade& Made, int32 Key) const
{
	const TSharedPtr<FSkinSet>* Whose = Made.Skin.IsValid() ? SkinOwns.Find(Key) : nullptr;
	const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>* Own = Whose && *Whose == Made.Skin ? HullOwns.Find(Key) : nullptr;
	return Own ? *Own : TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>();
}

bool AAirBattle::SkinOwnInks(int32 Key, TArray<UMaterialInterface*>& Inks, const UStaticMesh*& Body)
{
	const TSharedPtr<FSkinSet>* Set = SkinOwns.Find(Key);
	if (!Set || !Set->IsValid() || !SkinReady(*(*Set)->Of))
	{
		return false;
	}
	Inks = { (*Set)->Of->Inks[AirParts::HullPainted], (*Set)->Of->Inks[AirParts::HullPainted + 1] };
	Body = (*Set)->Of->Meshes[0];
	return true;
}

void AAirBattle::SkinFly(FPlaneMade& Made, UProceduralMeshComponent* Mesh, const AirShow::PlaneOut& P, double Away)
{
	const AirParts::FShape* Near = Made.bHull && Made.Skin.IsValid() ? AirParts::SkinShapeOf(Made.Shape) : nullptr;
	if (!Near)
	{
		return;
	}
	// (her stars and her group's colours, once they are laid)
	if (!Made.HullInk.IsValid())
	{
		const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe>* Laying = SkinLayings.Find(AirParts::Wide(AirHullKinds::LaidKey(AirParts::Narrow(Made.Shape))));
		Made.HullInk = Laying && (*Laying)->bMade ? HullOver((*Laying)->Mesh.Get(), Mesh, P.Key, Near->Middle) : nullptr;
		SkinDirty(Made.HullInk.Get(), *Made.Skin, P.Key);
	}
	// (and her own number, laid before she came near if there was the time: it is asked for in SkinAhead)
	if (!Made.HullOwnInk.IsValid() && Near->Numbers.Num() > 0)
	{
		if (const TSharedPtr<AirHull::FLaying, ESPMode::ThreadSafe> Own = SkinOwnOf(Made, P.Key))
		{
			Made.HullOwnInk = Own->bMade ? HullOver(Own->Mesh.Get(), Mesh, P.Key, Near->Middle) : nullptr;
			SkinDirty(Made.HullOwnInk.Get(), *Made.Skin, P.Key);
		}
		else
		{
			// (what was laid for another type she stood in as goes)
			HullOwns.Remove(P.Key);
			SkinOwns.Remove(P.Key);
			HullOwnWants.Add(P.Key, FHullWant{ P.Group, AirParts::NumberCoats(*Near), Away, false, Made.Shape });
		}
	}
	HullShow(Made, true);
	HullBay(Made, P.Bay);
}

AirHull::FPackRef AAirBattle::HullPackOf(const FPlaneMade& Made) const
{
	FString Why;
	return Made.Skin.IsValid() ? Made.Skin->Of->Pack : AirHull::Read(Why);
}

const TArray<FString>& AAirBattle::HullNamesOf(const FPlaneMade& Made) const
{
	return Made.Skin.IsValid() ? Made.Skin->Of->Names : HullNames;
}
