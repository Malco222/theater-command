#include "Battle/ShipCrew.h"

#include "Battle/LandMen.h"
#include "Battle/ShipCrewDress.h"
#include "Battle/StraightMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TextureResource.h"
#include "TheaterCommand.h"
#include "UObject/UObjectGlobals.h"

/**
 * FShipCrews' men near the eye in real cloth (Battle/ShipCrewCloth). They are drawn with the ground battle's ink for its dressed
 * soldiers as Battle/LandCloth draws those: a mesh at rest for each look at each level and one for each face, whose points carry
 * the two bones they ride on; a line of a picture a man, with his bones; eight numbers an instance. A navy's file is read and
 * its meshes' points laid out on the thread that reads its plain sailor; a mesh is then coloured for its look and handed over
 * (Battle/StraightMesh) the first time a man wants it, one mesh a frame.
 */
namespace
{
	TAutoConsoleVariable<int32> CVarCrewCloth(TEXT("tc.Battle.CrewCloth"), 1,
		TEXT("1: the sailors nearest the eye are drawn in real cloth (where living crews are on). 0: every sailor as those farther off."));

	constexpr int32 Levels = ShipCrew::Clothed::Levels;
	constexpr int32 LineFloats = LandClothPack::Wide * 4;
	/** A part's key: a kind's look at a level, or a navy's face at one (whatever his look: every man of the navy may have it). */
	int32 BodyKey(int32 Kind, int32 Look, int32 Level) { return ((Kind * 64 + Look) * 4 + Level) * 2; }
	int32 HeadKey(int32 Navy, int32 Face, int32 Level) { return ((Navy * 64 + Face) * 4 + Level) * 2 + 1; }

	/** A level's points as the buffers take them, each uncoloured: a colour is a look's. */
	StraightMesh::FLevel Laid(const LandMen::ClothLevel& From, double U)
	{
		StraightMesh::FLevel To;
		To.bFine = true;
		To.Points.SetNum(From.Points);
		To.MoreUvs.SetNum(2);
		To.MoreUvs[0].SetNumUninitialized(From.Points);
		To.MoreUvs[1].SetNumUninitialized(From.Points);
		for (int32 I = 0; I < From.Points; ++I)
		{
			const size_t K = static_cast<size_t>(I);
			StraightMesh::FPoint& P = To.Points[I];
			P.At = FVector3f(static_cast<float>(From.At[K * 3] * U), static_cast<float>(From.At[K * 3 + 1] * U), static_cast<float>(From.At[K * 3 + 2] * U));
			P.Normal = FVector3f(From.Facing[K * 3], From.Facing[K * 3 + 1], From.Facing[K * 3 + 2]).GetSafeNormal(1e-6f, FVector3f::UpVector);
			// (the relief is laid by the ink from the picture's own lie: any tangent across the facing will do)
			const FVector3f Across = FMath::Abs(P.Normal.Z) < 0.9f ? FVector3f::UpVector : FVector3f::ForwardVector;
			P.Along = FVector3f::CrossProduct(Across, P.Normal).GetSafeNormal(1e-6f, FVector3f::ForwardVector);
			P.Uv = FVector2f(From.Uv[K * 2], From.Uv[K * 2 + 1]);
			To.MoreUvs[0][I] = FVector2f(static_cast<float>(From.Part[K]), static_cast<float>(From.Part2[K]));
			To.MoreUvs[1][I] = FVector2f(From.W2[K], static_cast<float>(From.Kit[K]));
		}
		To.Begin(0);
		To.Corners.Reserve(static_cast<int32>(From.Triangles.size()));
		for (size_t K = 0; K + 2 < From.Triangles.size(); K += 3)
		{
			const uint32 A = From.Triangles[K], B = From.Triangles[K + 1], C = From.Triangles[K + 2];
			if (A != B && B != C && A != C)
			{
				To.Corners.Append({ A, B, C });
			}
		}
		return To;
	}

	/** Its points in a look's colours: the alpha tells the ink which tone of his goes on them (1 his cloth's, 2 his face's). */
	StraightMesh::FLevel Painted(const StraightMesh::FLevel& From, const LandMen::ClothLevel& Of, const ShipCrew::Clothed& Men, const ShipCrew::LookRow& Look)
	{
		StraightMesh::FLevel To = From;
		uint32 Known[256] = {};
		bool bKnown[256] = {};
		for (int32 I = 0; I < To.Points.Num(); ++I)
		{
			const size_t K = static_cast<size_t>(I);
			const uint8 Paint = Of.Paint[K];
			if (!bKnown[Paint])
			{
				bKnown[Paint] = true;
				Known[Paint] = Men.PaintOf(Look, Paint);
			}
			const auto Toned = [&Of, K](uint32 Channel, size_t Which)
			{
				const float By = Of.Tint.empty() ? 1.0f : Of.Tint[K * 3 + Which];
				return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(static_cast<float>(Channel & 0xFFu) * By), 0, 255));
			};
			const uint8 Kind = Of.Kind[K] == 1 ? 128 : Of.Kind[K] == 2 ? 255 : 0;
			To.Points[I].Colour = FColor(Toned(Known[Paint] >> 16, 0), Toned(Known[Paint] >> 8, 1), Toned(Known[Paint], 2), Kind);
		}
		return To;
	}
}

std::shared_ptr<FShipCrews::FCloth> FShipCrews::StartCloth(const std::string& File)
{
	const FString Navy(UTF8_TO_TCHAR(File.c_str()));
	if (!ClothInk || !Bones || !Owner.IsValid() || Cloths.Contains(Navy))
	{
		return nullptr;
	}
	Cloths.Add(Navy, nullptr);
	const auto Made = std::make_shared<FCloth>();
	Made->File = File;
	Made->U = U;
	if (!FPaths::FileExists(Made->Path()))
	{
		return nullptr;
	}
	// (its pictures now, as her ship is laid and before the battle is seen: 14 MB a navy on the card)
	static const TCHAR* const Names[Levels] = { TEXT("A"), TEXT("B"), TEXT("C") };
	for (int32 Level = 0; Level < Levels; ++Level)
	{
		const auto Picture = [&File, Level](const TCHAR* Kind)
		{
			const FString Name = FString::Printf(TEXT("T_Cloth_%s_sailor_%s_%s"), UTF8_TO_TCHAR(File.c_str()), Names[Level], Kind);
			return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Textures/Men/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		};
		UTexture2D* Relief = Picture(TEXT("N"));
		UTexture2D* Wear = Picture(TEXT("M"));
		UMaterialInstanceDynamic* Ink = Relief && Wear ? UMaterialInstanceDynamic::Create(ClothInk, Owner.Get()) : nullptr;
		if (!Ink)
		{
			UE_LOG(LogTheater, Warning, TEXT("Ships' crews: the %s sailor's cloth has no pictures in the content (Tools/build_content.py, TC_REBUILD=M_LandCloth): his navy is drawn plain near the eye too."),
				UTF8_TO_TCHAR(File.c_str()));
			return nullptr;
		}
		Ink->SetTextureParameterValue(TEXT("ClothRelief"), Relief);
		Ink->SetTextureParameterValue(TEXT("ClothWear"), Wear);
		Ink->SetTextureParameterValue(TEXT("Bones"), Bones);
		Ink->SetScalarParameterValue(TEXT("UnitsPerMetre"), static_cast<float>(U));
		// (what soils a sailor is oil and soot, not a field's mud: Tools/battle_units/cloth_men/filed.py, OIL)
		Ink->SetVectorParameterValue(TEXT("Soil"), FLinearColor(0.030f, 0.026f, 0.021f));
		Ink->SetScalarParameterValue(TEXT("Rain"), 0.12f); // (spray: a little damp in all weathers)
		Ink->SetScalarParameterValue(TEXT("Snow"), 0.0f);
		Kept.Add(Ink);
		Made->Inks[Level] = Ink;
	}
	Made->Number = Cloths.Num();
	Cloths.Add(Navy, Made);
	return Made;
}

void FShipCrews::ReadCloth(FCloth& Of, const LandMen::Soldier& Plain)
{
	const double Began = FPlatformTime::Seconds();
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *Of.Path(), FILEREAD_Silent))
	{
		Of.Error = "a file is missing";
	}
	else if (Of.Men.Make(Plain, std::string(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num())), Of.Error))
	{
		for (int32 Level = 0; Level < Levels; ++Level)
		{
			Of.Body[Level] = Laid(Of.Men.Of().Body[Level], Of.U);
			for (const LandMen::ClothLevel& Head : Of.Men.Of().Heads[Level])
			{
				Of.Heads[Level].push_back(Laid(Head, Of.U));
			}
		}
		Of.Men.Forget();
		Of.bGood = true;
	}
	Of.Seconds = FPlatformTime::Seconds() - Began;
	Of.bDone.store(true, std::memory_order_release);
}

void FShipCrews::ReadyCloth()
{
	ClothInk = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_LandCloth.M_LandCloth"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!ClothInk)
	{
		UE_LOG(LogTheater, Warning, TEXT("Ships' crews: M_LandCloth is missing (Tools/build_content.py makes it, TC_REBUILD=M_LandCloth): the sailors near the eye are drawn plain."));
		return;
	}
	Kept.AddUnique(ClothInk);
	Bones = UTexture2D::CreateTransient(LandClothPack::Wide, ShipCrew::Wardrobe::Lines, PF_A32B32G32R32F);
	if (!Bones || !Bones->GetPlatformData() || Bones->GetPlatformData()->Mips.Num() == 0)
	{
		Bones = nullptr;
		return;
	}
	Bones->CompressionSettings = TC_HDR_F32;
	Bones->SRGB = false;
	Bones->Filter = TF_Nearest;
	Bones->AddressX = TA_Clamp;
	Bones->AddressY = TA_Clamp;
	Bones->NeverStream = true;
	FTexture2DMipMap& Mip = Bones->GetPlatformData()->Mips[0];
	const int64 Bytes = static_cast<int64>(LineFloats) * ShipCrew::Wardrobe::Lines * static_cast<int64>(sizeof(float));
	Mip.BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memzero(Mip.BulkData.Realloc(Bytes), Bytes);
	Mip.BulkData.Unlock();
	Bones->UpdateResource();
	Kept.Add(Bones);
}

bool FShipCrews::MakeClothPart(int32 Key, const StraightMesh::FLevel& From, UMaterialInterface* Ink)
{
	AActor* Scene = Owner.Get();
	if (!Scene)
	{
		return false;
	}
	UStaticMesh* Mesh = NewObject<UStaticMesh>(Scene, MakeUniqueObjectName(Scene, UStaticMesh::StaticClass(), FName(TEXT("ShipCrewCloth"))));
	Mesh->GetStaticMaterials().Add(FStaticMaterial(Ink, TEXT("Ink")));
	TArray<StraightMesh::FLevel> One;
	One.Add(From);
	if (!StraightMesh::Build(*Mesh, One))
	{
		return false;
	}
	// (the card leaves out an instance by the mesh's box, which is his at rest: grown to hold him lying, reaching and climbing)
	const FVector Over(U * 1.8, U * 1.8, U * 0.8);
	Mesh->SetPositiveBoundsExtension(Over);
	Mesh->SetNegativeBoundsExtension(Over);
	Mesh->CalculateExtendedBounds();
	ClothParts.FindOrAdd(Key).Copies = AddCopies(Mesh, Ink, true, LandClothPack::Numbers);
	return true;
}

bool FShipCrews::MakeCloth(int32 Kind, int32 Look, int32 Level, int32 Face, int32& Most)
{
	const FCloth* Of = ClothBy[static_cast<size_t>(Kind)];
	if (!Of)
	{
		return false;
	}
	bool bAny = false;
	const auto Make = [this, Of, Level, &Most, &bAny](int32 Key, const StraightMesh::FLevel& Points, const LandMen::ClothLevel& Paints, const ShipCrew::LookRow& Row)
	{
		if (Most <= 0 || ClothParts.FindOrAdd(Key).bTried)
		{
			return;
		}
		ClothParts[Key].bTried = true;
		--Most;
		bAny = true;
		if (!MakeClothPart(Key, Painted(Points, Paints, Of->Men, Row), Of->Inks[Level]))
		{
			UE_LOG(LogTheater, Warning, TEXT("Ships' crews: a mesh of the %s sailor's cloth could not be made; those men are drawn plain."), UTF8_TO_TCHAR(Of->File.c_str()));
		}
	};
	const LandMen::Cloth& File = Of->Men.Of();
	Look = ClothLook(Kind, Look);
	Make(BodyKey(Kind, Look, Level), Of->Body[Level], File.Body[Level], Fleet.Kinds()[static_cast<size_t>(Kind)].Looks[static_cast<size_t>(Look)]);
	if (Face < Of->Men.Faces(Level))
	{
		Make(HeadKey(Of->Number, Face, Level), Of->Heads[Level][static_cast<size_t>(Face)], File.Heads[Level][static_cast<size_t>(Face)], ShipCrew::LookRow());
	}
	return bAny;
}

int32 FShipCrews::ClothLook(int32 Kind, int32 Look) const
{
	const int32 Same = Fleet.Kinds()[static_cast<size_t>(Kind)].Looks[static_cast<size_t>(Look)].Same;
	return Same >= 0 ? Same : Look;
}

void FShipCrews::ChooseCloth(int32 Most)
{
	Dressed.clear();
	if (!ClothInk || !Bones || CVarCrewCloth.GetValueOnGameThread() == 0)
	{
		for (ShipCrew::Picture::Row& Row : Shown.Rows)
		{
			for (ShipCrew::Drawn& Man : Row.Men)
			{
				Man.bInCloth = false;
			}
		}
		return;
	}
	Navies.clear();
	ClothBy.clear();
	for (const ShipCrew::Kind& Kind : Fleet.Kinds())
	{
		const FCloth* Of = ClothOf(Kind.File);
		ClothBy.push_back(Of);
		Navies.push_back(Of ? &Of->Men : nullptr);
	}
	const auto Has = [this](int32 Key)
	{
		const FClothPart* Part = ClothParts.Find(Key);
		return Part && Part->Copies.IsValid();
	};
	const ShipCrew::Wardrobe::May Can = [this, &Has](int Of, int Look, int Level, int Face)
	{
		const FCloth& Navy = *ClothBy[static_cast<size_t>(Of)];
		return Has(BodyKey(Of, ClothLook(Of, Look), Level)) && (Navy.Men.Faces(Level) == 0 || Has(HeadKey(Navy.Number, Face, Level)));
	};
	Wardrobe.Choose(Shown, Navies, Can, Dressed, ClothWanted);
	bool bMade = false;
	for (const ShipCrew::Wardrobe::Want& Want : ClothWanted)
	{
		if (Most <= 0)
		{
			break;
		}
		bMade = MakeCloth(Want.Of, Want.Look, Want.Level, Want.Face, Most) || bMade;
	}
	if (bMade && bAtOnce)
	{
		Wardrobe.Choose(Shown, Navies, Can, Dressed, ClothWanted);
	}
	Wardrobe.Dress(Navies, Fleet.Kinds(), Dressed);
	if (!bMade && !bAtOnce && bAllMade)
	{
		// (nothing asked for and the plain men all made: a man of every navy at every level, one mesh a frame, so that the card's
		// own work for his ink is behind him when the eye first comes near)
		int32 One = 1;
		for (int32 Kind = 0; Kind < static_cast<int32>(ClothBy.size()) && One > 0; ++Kind)
		{
			for (int32 Level = Levels - 1; Level >= 0 && One > 0; --Level)
			{
				MakeCloth(Kind, 0, Level, 0, One);
			}
		}
	}
}

const FShipCrews::FCloth* FShipCrews::ClothOf(const std::string& File)
{
	const std::shared_ptr<FCloth>* Known = Cloths.Find(FString(UTF8_TO_TCHAR(File.c_str())));
	FCloth* Of = Known ? Known->get() : nullptr;
	if (!Of || !Of->bDone.load(std::memory_order_acquire))
	{
		return nullptr;
	}
	if (!Of->bTold)
	{
		Of->bTold = true;
		if (Of->bGood)
		{
			UE_LOG(LogTheater, Log, TEXT("Ships' crews: the %s sailor's cloth read and posed in %.0f ms: %d, %d and %d points, %d faces."), UTF8_TO_TCHAR(Of->File.c_str()), Of->Seconds * 1000.0,
				Of->Body[0].Points.Num(), Of->Body[1].Points.Num(), Of->Body[2].Points.Num(), Of->Men.Faces(0));
		}
		else
		{
			UE_LOG(LogTheater, Warning, TEXT("Ships' crews: the %s sailor's cloth does not read (%s): his navy is drawn plain near the eye too."), UTF8_TO_TCHAR(Of->File.c_str()), UTF8_TO_TCHAR(Of->Error.c_str()));
		}
	}
	return Of->bGood ? Of : nullptr;
}

void FShipCrews::SendBones()
{
	// (a copy for the drawing thread, the lines one under another, freed when they are on the card: as Battle/LandCloth)
	std::vector<std::pair<int, int>> Runs;
	LandClothPack::Runs(Wardrobe.Marked(), Runs);
	if (Runs.empty())
	{
		return;
	}
	int32 Rows = 0;
	for (const std::pair<int, int>& Run : Runs)
	{
		Rows += Run.second;
	}
	const int32 Count = static_cast<int32>(Runs.size());
	constexpr size_t Each = static_cast<size_t>(LineFloats);
	float* Copy = static_cast<float*>(FMemory::Malloc(static_cast<size_t>(Rows) * Each * sizeof(float)));
	FUpdateTextureRegion2D* Regions = new FUpdateTextureRegion2D[Count];
	int32 Row = 0;
	for (int32 K = 0; K < Count; ++K)
	{
		const std::pair<int, int>& Run = Runs[static_cast<size_t>(K)];
		FMemory::Memcpy(Copy + static_cast<size_t>(Row) * Each, Wardrobe.Cells().data() + static_cast<size_t>(Run.first) * Each, static_cast<size_t>(Run.second) * Each * sizeof(float));
		Regions[K] = FUpdateTextureRegion2D(0, static_cast<uint32>(Run.first), 0, Row, LandClothPack::Wide, static_cast<uint32>(Run.second));
		Row += Run.second;
	}
	Bones->UpdateTextureRegions(0, static_cast<uint32>(Count), Regions, static_cast<uint32>(Each * sizeof(float)), 4 * sizeof(float), reinterpret_cast<uint8*>(Copy),
		[](uint8* Data, const FUpdateTextureRegion2D* Sent)
		{
			FMemory::Free(Data);
			delete[] Sent;
		});
}

void FShipCrews::DrawCloth()
{
	if (!ClothInk || !Bones || (Dressed.empty() && ClothParts.IsEmpty()))
	{
		return;
	}
	for (TPair<int32, FClothPart>& Each : ClothParts)
	{
		Each.Value.Now.Reset();
	}
	for (const ShipCrew::InCloth& Man : Dressed)
	{
		ClothParts.FindOrAdd(BodyKey(Man.Of, ClothLook(Man.Of, Man.Look), Man.Level)).Now.Add(&Man);
		const FCloth& Of = *ClothBy[static_cast<size_t>(Man.Of)];
		if (Of.Men.Faces(Man.Level) > 0)
		{
			ClothParts.FindOrAdd(HeadKey(Of.Number, Man.Face, Man.Level)).Now.Add(&Man);
		}
	}
	for (TPair<int32, FClothPart>& Each : ClothParts)
	{
		UInstancedStaticMeshComponent* Copies = Each.Value.Copies.Get();
		if (!Copies)
		{
			continue;
		}
		At.Reset();
		Before.Reset();
		Carried.Reset();
		for (const ShipCrew::InCloth* Man : Each.Value.Now)
		{
			At.Add(TransformOf(Man->Man->Now));
			Before.Add(TransformOf(Man->Man->Before));
			Carried.Append(Man->Numbers, LandClothPack::Numbers);
		}
		Send(Copies, LandClothPack::Numbers);
	}
	if (!Dressed.empty())
	{
		SendBones();
		if (!bClothTold)
		{
			bClothTold = true;
			UE_LOG(LogTheater, Log, TEXT("Ships' crews: the first sailors in cloth, %d of them."), static_cast<int32>(Dressed.size()));
		}
	}
}
