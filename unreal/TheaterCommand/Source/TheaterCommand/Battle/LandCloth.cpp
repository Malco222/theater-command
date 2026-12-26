#include "Battle/LandCloth.h"

#include "Battle/LandClothPlain.h"
#include "Battle/LandMen.h"
#include "Battle/StraightMesh.h"
#include "Campaign/TheaterSpeed.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Async/ParallelFor.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "TextureResource.h"
#include "TheaterCommand.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	constexpr int32 Sizes = LandMen::Cloth::Levels;
	constexpr int32 Farthest = Sizes - 1;
	constexpr int32 LineFloats = LandClothPack::Wide * 4;

	UTexture2D* PictureOf(const std::string& Name, const TCHAR* Kind)
	{
		const FString Asset = FString(UTF8_TO_TCHAR(Name.c_str())) + Kind;
		return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Textures/Men/%s.%s"), *Asset, *Asset), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	/** A mesh of the men's to be: points (metres, his own axes), their facings, colours (sRGB, alpha as the ink reads it),
	 * up to four texture coordinates a point and the triangles. */
	struct FShape
	{
		int32 Points = 0;
		const float* At = nullptr;
		const float* Facing = nullptr;
		const std::vector<uint32_t>* Triangles = nullptr;
		TArray<FColor> Colours;
		TArray<FVector2f> Uv[4];
		int32 Uvs = 1;
		/** (the picture's place on a 2048 sheet and a nearer man's facing: kept whole, not in halfs) */
		bool bFine = false;
	};

	/** (Speed, 25 December 2026: where a growth's time goes, said in a line of its own after it. The first piece of a live
	 * battle stood 0.4 to 1.0 s on the Mac making these, about 4 ms a part, and the log could not say which half was dear:
	 * the points laid into the engine's description, or the engine's own build. Seconds, summed on the game thread and
	 * emptied by Grow; nothing is done differently for it.) */
	struct FDressClock
	{
		double Describe = 0.0, Build = 0.0, Part = 0.0, Ink = 0.0;
		int32 Meshes = 0, Points = 0, Triangles = 0;
		/** (tc.Speed.StraightCloth) of the meshes, those filled over the cores beforehand */
		int32 Straight = 0;
	};
	FDressClock DressClock;

	/** (adds the seconds it lived to one count of the clock's) */
	struct FDressLap
	{
		double& To;
		double From;
		explicit FDressLap(double& InTo) : To(InTo), From(FPlatformTime::Seconds()) {}
		~FDressLap() { To += FPlatformTime::Seconds() - From; }
	};

	/** One point of a shape as a mesh takes it, whichever way that is made: its place, its facing, the way along it. (The
	 * relief is laid by the ink from the picture's own lie: any tangent across the facing will do.) */
	StraightMesh::FPoint ShapePoint(const FShape& S, int32 I, double U)
	{
		const float* At = S.At + static_cast<size_t>(I) * 3;
		const float* F = S.Facing + static_cast<size_t>(I) * 3;
		StraightMesh::FPoint P;
		P.At = FVector3f(static_cast<float>(At[0] * U), static_cast<float>(At[1] * U), static_cast<float>(At[2] * U));
		P.Normal = FVector3f(F[0], F[1], F[2]).GetSafeNormal(1e-6f, FVector3f::UpVector);
		const FVector3f Across = FMath::Abs(P.Normal.Z) < 0.9f ? FVector3f::UpVector : FVector3f::ForwardVector;
		P.Along = FVector3f::CrossProduct(Across, P.Normal).GetSafeNormal(1e-6f, FVector3f::ForwardVector);
		P.Colour = S.Colours[I];
		return P;
	}

	bool Whole(const FShape& S)
	{
		return S.Points > 0 && S.At && S.Facing && S.Triangles && !S.Triangles->empty() && S.Colours.Num() == S.Points;
	}

	/** (tc.Speed.StraightCloth) A shape's drawing buffers filled, on any thread, and the triangles in them: the points and
	 * the triangles that MeshOf describes, in the same order. Not valid where MeshOf would make nothing of it. */
	StraightMesh::FFilled FilledOf(const FShape& S, double U, int32& OutTriangles)
	{
		OutTriangles = 0;
		if (!Whole(S))
		{
			return StraightMesh::FFilled();
		}
		TArray<StraightMesh::FLevel> Levels;
		StraightMesh::FLevel& To = Levels.AddDefaulted_GetRef();
		To.bFine = S.bFine;
		To.Points.SetNumUninitialized(S.Points);
		// (its pairs, the first a point's own, and a nought one after them: an ink that asks for a pair past the last is
		// given the last, and the engine's build has noughts there)
		To.MoreUvs.SetNum(S.Uvs);
		for (int32 C = 0; C < S.Uvs; ++C)
		{
			To.MoreUvs[C].SetNumZeroed(S.Points);
		}
		const auto Pair = [&S](int32 C, int32 I) { return S.Uv[C].IsValidIndex(I) ? S.Uv[C][I] : FVector2f::ZeroVector; };
		for (int32 I = 0; I < S.Points; ++I)
		{
			To.Points[I] = ShapePoint(S, I, U);
			To.Points[I].Uv = Pair(0, I);
			for (int32 C = 1; C < S.Uvs; ++C)
			{
				To.MoreUvs[C - 1][I] = Pair(C, I);
			}
		}
		To.Begin(0);
		To.Corners.Reserve(static_cast<int32>(S.Triangles->size()));
		const uint32_t Count = static_cast<uint32_t>(S.Points);
		for (size_t K = 0; K + 2 < S.Triangles->size(); K += 3)
		{
			const uint32_t A = (*S.Triangles)[K], B = (*S.Triangles)[K + 1], C = (*S.Triangles)[K + 2];
			if (A >= Count || B >= Count || C >= Count)
			{
				return StraightMesh::FFilled();
			}
			if (A != B && B != C && A != C)
			{
				To.Corners.Append({ static_cast<uint32>(A), static_cast<uint32>(B), static_cast<uint32>(C) });
			}
		}
		OutTriangles = To.Corners.Num() / 3;
		return StraightMesh::Prepare(Levels, false);
	}

	/** A mesh of the men's, with its one ink and nothing in it yet. */
	UStaticMesh* EmptyMesh(UObject* Owner, UMaterialInterface* Ink)
	{
		UStaticMesh* Made = NewObject<UStaticMesh>(Owner, MakeUniqueObjectName(Owner, UStaticMesh::StaticClass(), FName(TEXT("LandClothMesh"))));
		Made->GetStaticMaterials().Add(FStaticMaterial(Ink, TEXT("Ink")));
		return Made;
	}

	UStaticMesh* MeshOf(UObject* Owner, const FShape& S, UMaterialInterface* Ink, double U)
	{
		if (!Owner || !Ink || !Whole(S))
		{
			return nullptr;
		}
		const double DescribeFrom = FPlatformTime::Seconds();
		FMeshDescription D;
		FStaticMeshAttributes Attributes(D);
		Attributes.Register();
		auto Positions = Attributes.GetVertexPositions();
		auto Normals = Attributes.GetVertexInstanceNormals();
		auto Tangents = Attributes.GetVertexInstanceTangents();
		auto Signs = Attributes.GetVertexInstanceBinormalSigns();
		auto Colours = Attributes.GetVertexInstanceColors();
		auto Uvs = Attributes.GetVertexInstanceUVs();
		Uvs.SetNumChannels(S.Uvs);
		const FPolygonGroupID Group = D.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Ink");
		D.ReserveNewVertices(S.Points);
		D.ReserveNewVertexInstances(S.Points);
		D.ReserveNewTriangles(static_cast<int32>(S.Triangles->size() / 3));
		TArray<FVertexInstanceID> Corners;
		Corners.SetNum(S.Points);
		for (int32 I = 0; I < S.Points; ++I)
		{
			const StraightMesh::FPoint P = ShapePoint(S, I, U);
			const FVertexID Vertex = D.CreateVertex();
			Positions[Vertex] = P.At;
			const FVertexInstanceID Corner = D.CreateVertexInstance(Vertex);
			Normals[Corner] = P.Normal;
			Tangents[Corner] = P.Along;
			Signs[Corner] = 1.0f;
			Colours[Corner] = FVector4f(FLinearColor(P.Colour));
			for (int32 C = 0; C < S.Uvs; ++C)
			{
				Uvs.Set(Corner, C, S.Uv[C].IsValidIndex(I) ? S.Uv[C][I] : FVector2f::ZeroVector);
			}
			Corners[I] = Corner;
		}
		int32 Laid = 0;
		for (size_t K = 0; K + 2 < S.Triangles->size(); K += 3)
		{
			const uint32_t A = (*S.Triangles)[K], B = (*S.Triangles)[K + 1], C = (*S.Triangles)[K + 2];
			const uint32_t Count = static_cast<uint32_t>(S.Points);
			if (A >= Count || B >= Count || C >= Count)
			{
				return nullptr;
			}
			if (A == B || B == C || A == C)
			{
				continue;
			}
			const FVertexInstanceID Three[3] = { Corners[static_cast<int32>(A)], Corners[static_cast<int32>(B)], Corners[static_cast<int32>(C)] };
			D.CreateTriangle(Group, TArrayView<const FVertexInstanceID>(Three, 3));
			++Laid;
		}
		if (Laid == 0)
		{
			return nullptr;
		}
		const double BuildFrom = FPlatformTime::Seconds();
		UStaticMesh* Made = EmptyMesh(Owner, Ink);
		TArray<const FMeshDescription*> Levels;
		Levels.Add(&D);
		TArray<UStaticMesh::FBuildMeshDescriptionsLODParams> Fine;
		UStaticMesh::FBuildMeshDescriptionsLODParams& First = Fine.AddDefaulted_GetRef();
		First.bUseFullPrecisionUVs = S.bFine;
		First.bUseHighPrecisionTangentBasis = S.bFine;
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bMarkPackageDirty = false;
		Params.bBuildSimpleCollision = false;
		Params.bCommitMeshDescription = false;
		Params.bFastBuild = true;
		Params.PerLODOverrides = Fine;
		Made->BuildFromMeshDescriptions(Levels, Params);
		DressClock.Describe += BuildFrom - DescribeFrom;
		DressClock.Build += FPlatformTime::Seconds() - BuildFrom;
		++DressClock.Meshes;
		DressClock.Points += S.Points;
		DressClock.Triangles += Laid;
		return Made;
	}

	/** A dressed level's shape, in the set's army's colours. On any thread: the crowd is only read. */
	bool ClothShape(const LandMen::Crowd& Men, int32 Set, const LandMen::ClothLevel& From, bool bFar, FShape& S)
	{
		const size_t Count = static_cast<size_t>(FMath::Max(0, From.Points));
		if (Count == 0 || From.At.size() != Count * 3 || From.Facing.size() != Count * 3)
		{
			return false;
		}
		S.Points = From.Points;
		S.At = From.At.data();
		S.Facing = From.Facing.data();
		S.Triangles = &From.Triangles;
		S.Uvs = bFar ? 4 : 3;
		S.bFine = !bFar;
		S.Colours.SetNumUninitialized(From.Points);
		for (int32 C = 0; C < S.Uvs; ++C)
		{
			S.Uv[C].SetNumUninitialized(From.Points);
		}
		TMap<int32, uint32> Paints;
		for (int32 I = 0; I < From.Points; ++I)
		{
			const size_t K = static_cast<size_t>(I);
			const int32 Paint = From.Paint[K];
			uint32* Known = Paints.Find(Paint);
			const uint32 Rgb = Known ? *Known : Paints.Add(Paint, Men.ClothPaint(Set, Paint));
			const auto Toned = [&From, K](uint32 Channel, size_t Which)
			{
				const float By = From.Tint.empty() ? 1.0f : From.Tint[K * 3 + Which];
				return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(static_cast<float>(Channel & 0xFFu) * By), 0, 255));
			};
			// (his cloth's tone goes on kind 1, his face's on 2: the ink reads the alpha, a half and whole)
			const uint8 Kind = From.Kind[K] == 1 ? 128 : From.Kind[K] == 2 ? 255 : 0;
			S.Colours[I] = FColor(Toned(Rgb >> 16, 0), Toned(Rgb >> 8, 1), Toned(Rgb, 2), Kind);
			const float* Mul = From.Mul.empty() ? nullptr : &From.Mul[K * 4];
			S.Uv[0][I] = bFar ? (Mul ? FVector2f(Mul[0], Mul[1]) : FVector2f(0.5f, 0.0f)) : From.Uv.empty() ? FVector2f::ZeroVector : FVector2f(From.Uv[K * 2], From.Uv[K * 2 + 1]);
			S.Uv[1][I] = FVector2f(static_cast<float>(From.Part[K]), static_cast<float>(From.Part2[K]));
			S.Uv[2][I] = FVector2f(From.W2[K], static_cast<float>(From.Kit[K]));
			if (bFar)
			{
				S.Uv[3][I] = Mul ? FVector2f(Mul[2], Mul[3]) : FVector2f(0.0f, 0.9f);
			}
		}
		return true;
	}

	/** A helmet of another finish at a level, and the points it is made of. */
	struct FHatShape
	{
		std::vector<float> At, Facing;
		LandMen::Look Paint;
		FVector Middle = FVector::ZeroVector;
	};

	/** Its shape: S reads out of From, which outlives it. On any thread, as ClothShape. */
	bool HatShape(const LandMen::Crowd& Men, int32 Set, int32 Finish, int32 Level, FHatShape& From, FShape& S)
	{
		const LandMen::Lod L = Level < 2 ? LandMen::Near : Level < Farthest ? LandMen::Mid : LandMen::Far;
		const LandMen::Look& Paint = From.Paint;
		if (!Men.HatMesh(Set, Finish, L, From.At, From.Facing, From.Paint) || Paint.Points <= 0 || From.At.size() != static_cast<size_t>(Paint.Points) * 3 || From.Facing.size() != From.At.size())
		{
			return false;
		}
		S.Points = Paint.Points;
		S.At = From.At.data();
		S.Facing = From.Facing.data();
		S.Triangles = &Paint.Triangles;
		S.Colours.SetNumUninitialized(S.Points);
		From.Middle = FVector::ZeroVector;
		for (int32 I = 0; I < S.Points; ++I)
		{
			const size_t K = static_cast<size_t>(I) * 3;
			S.Colours[I] = K + 2 < Paint.Rgb.size() ? FColor(Paint.Rgb[K], Paint.Rgb[K + 1], Paint.Rgb[K + 2], Paint.Alpha(static_cast<size_t>(I))) : FColor(90, 90, 80, 255);
			From.Middle += FVector(From.At[K], From.At[K + 1], From.At[K + 2]);
		}
		From.Middle /= static_cast<double>(S.Points);
		return true;
	}

	/** (tc.Speed.StraightCloth) A mesh worked out and filled ahead, for the game thread to finish. */
	struct FAhead
	{
		StraightMesh::FFilled Filled;
		int32 Points = 0, Triangles = 0;
		FVector Middle = FVector::ZeroVector; // (a helmet's)
	};

	/** The mesh of what was filled ahead; none where nothing was. */
	UStaticMesh* AheadMesh(UObject* Owner, FAhead* Of, UMaterialInterface* Ink)
	{
		if (!Owner || !Ink || !Of || !Of->Filled.IsValid())
		{
			return nullptr;
		}
		const double BuildFrom = FPlatformTime::Seconds();
		UStaticMesh* Made = EmptyMesh(Owner, Ink);
		if (!StraightMesh::Finish(*Made, MoveTemp(Of->Filled)))
		{
			return nullptr;
		}
		DressClock.Build += FPlatformTime::Seconds() - BuildFrom;
		++DressClock.Meshes;
		++DressClock.Straight;
		DressClock.Points += Of->Points;
		DressClock.Triangles += Of->Triangles;
		return Made;
	}

	/** A dressed level as a mesh, in the set's army's colours: finished where it was filled ahead, made whole here where not. */
	UStaticMesh* ClothMesh(UObject* Owner, const LandMen::Crowd& Men, int32 Set, const LandMen::ClothLevel& From, bool bFar, bool bThrown, UMaterialInterface* Ink, double U, FAhead* Ready = nullptr)
	{
		UStaticMesh* Mesh = AheadMesh(Owner, Ready, Ink);
		if (!Mesh)
		{
			FShape S;
			if (!ClothShape(Men, Set, From, bFar, S))
			{
				return nullptr;
			}
			Mesh = MeshOf(Owner, S, Ink, U);
		}
		if (Mesh)
		{
			// (the card culls an instance by the mesh's bounds, which are his at rest: grown to hold him lying and reaching,
			// or thrown by a shell, his limb farther)
			const FVector Over = bThrown ? FVector(U * 8.0, U * 8.0, U * 4.0) : FVector(U * 1.8, U * 1.8, U * 0.8);
			Mesh->SetPositiveBoundsExtension(Over);
			Mesh->SetNegativeBoundsExtension(Over);
			Mesh->CalculateExtendedBounds();
		}
		return Mesh;
	}
}

struct FLandCloth::FReady
{
	/** By PartId, bShade true. */
	TMap<int64, FAhead> Meshes;
	FAhead* Of(int64 Id) { return Meshes.Find(Id); }
};

FLandCloth::FLandCloth(AActor* InOwner, USceneComponent* InParent, UMaterialInterface* InNear, UMaterialInterface* InFar, UMaterialInterface* InInk,
	double InUnitsPerMetre, TArray<TObjectPtr<UObject>>& InKeep)
	: Owner(InOwner)
	, Parent(InParent)
	, NearInk(InNear)
	, FarInk(InFar)
	, Ink(InInk)
	, U(InUnitsPerMetre)
	, Keep(&InKeep)
{
	// (Its two inks held from here on. In a live battle no man is there yet and no ink of theirs is made: held by nothing,
	// both were freed whenever the engine's clear-out ran between the field's opening and the first piece, and every man
	// of that battle was drawn undressed: 32 of the 65 live land battles in the logs of the Mac of 23 and 24 December 2026.)
	for (UMaterialInterface* Held : { InNear, InFar })
	{
		if (Held)
		{
			Keep->AddUnique(Held);
		}
	}
	OneAt.SetNum(1);
	OneBefore.SetNum(1);
}

bool FLandCloth::HasPictures(const LandMen::Cloth& File)
{
	for (const std::string& Name : File.Picture)
	{
		if (!Name.empty() && (!PictureOf(Name, TEXT("_N")) || !PictureOf(Name, TEXT("_M"))))
		{
			return false;
		}
	}
	return true;
}

void FLandCloth::SetWeather(const FLinearColor& InSoil, float InRain, float InSnow)
{
	Soil = InSoil;
	Rain = InRain;
	Snow = InSnow;
	for (const TPair<FString, TWeakObjectPtr<UMaterialInstanceDynamic>>& Each : Inks)
	{
		if (UMaterialInstanceDynamic* One = Each.Value.Get())
		{
			One->SetVectorParameterValue(TEXT("Soil"), Soil);
			One->SetScalarParameterValue(TEXT("Rain"), Rain);
			One->SetScalarParameterValue(TEXT("Snow"), Snow);
		}
	}
}

UMaterialInstanceDynamic* FLandCloth::InkFor(const LandMen::Cloth& File, int32 Level)
{
	const std::string& Name = File.Picture[Level];
	const FString Id(UTF8_TO_TCHAR(Name.c_str()));
	if (const TWeakObjectPtr<UMaterialInstanceDynamic>* Known = Inks.Find(Id))
	{
		return Known->Get();
	}
	const FDressLap InkLap(DressClock.Ink);
	UMaterialInterface* From = Name.empty() ? FarInk.Get() : NearInk.Get();
	UMaterialInstanceDynamic* Made = From && Owner.IsValid() ? UMaterialInstanceDynamic::Create(From, Owner.Get()) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	if (UMaterialInstance* Men = Cast<UMaterialInstance>(Ink.Get()))
	{
		Made->CopyParameterOverrides(Men);
	}
	if (!Name.empty())
	{
		UTexture2D* Relief = PictureOf(Name, TEXT("_N"));
		UTexture2D* Wear = PictureOf(Name, TEXT("_M"));
		if (!Relief || !Wear)
		{
			return nullptr;
		}
		Made->SetTextureParameterValue(TEXT("ClothRelief"), Relief);
		Made->SetTextureParameterValue(TEXT("ClothWear"), Wear);
	}
	Made->SetTextureParameterValue(TEXT("Bones"), Bones.Get());
	Made->SetScalarParameterValue(TEXT("UnitsPerMetre"), static_cast<float>(U));
	Made->SetVectorParameterValue(TEXT("Soil"), Soil);
	Made->SetScalarParameterValue(TEXT("Rain"), Rain);
	Made->SetScalarParameterValue(TEXT("Snow"), Snow);
	Keep->Add(Made);
	Inks.Add(Id, Made);
	return Made;
}

void FLandCloth::MakeBones(int32 Men)
{
	const int32 Wanted = LandClothPack::LinesFor(Men);
	if (Bones.IsValid() && Lines >= Wanted)
	{
		return;
	}
	Lines = FMath::Max3(Wanted, Lines * 2, 960);
	Cells.resize(static_cast<size_t>(Lines) * LineFloats, 0.0f);
	Marked.assign(static_cast<size_t>(Lines), 0);
	UTexture2D* Picture = UTexture2D::CreateTransient(LandClothPack::Wide, Lines, PF_A32B32G32R32F);
	if (!Picture || !Picture->GetPlatformData() || Picture->GetPlatformData()->Mips.Num() == 0)
	{
		Bones.Reset();
		return;
	}
	Picture->CompressionSettings = TC_HDR_F32;
	Picture->SRGB = false;
	Picture->Filter = TF_Nearest;
	Picture->AddressX = TA_Clamp;
	Picture->AddressY = TA_Clamp;
	Picture->NeverStream = true;
	{
		FTexture2DMipMap& Mip = Picture->GetPlatformData()->Mips[0];
		const int64 Bytes = static_cast<int64>(Cells.size()) * static_cast<int64>(sizeof(float));
		Mip.BulkData.Lock(LOCK_READ_WRITE);
		void* To = Mip.BulkData.Realloc(Bytes);
		FMemory::Memcpy(To, Cells.data(), Bytes);
		Mip.BulkData.Unlock();
	}
	Picture->UpdateResource();
	Keep->Add(Picture);
	Bones = Picture;
	for (const TPair<FString, TWeakObjectPtr<UMaterialInstanceDynamic>>& Each : Inks)
	{
		if (UMaterialInstanceDynamic* One = Each.Value.Get())
		{
			One->SetTextureParameterValue(TEXT("Bones"), Picture);
		}
	}
}

bool FLandCloth::Grow(const LandMen::Crowd& Men, bool bAgain)
{
	if (!NearInk.IsValid() || !FarInk.IsValid() || !Ink.IsValid() || !Owner.IsValid() || !Keep)
	{
		return false;
	}
	const double Began = FPlatformTime::Seconds();
	DressClock = FDressClock();
	if (bAgain)
	{
		OutAll();
		GrownTo = 0;
	}
	Drawn.SetNum(FMath::Max(0, Men.Count()));
	MakeBones(Men.Count());
	if (!Bones.IsValid())
	{
		return false;
	}
	const int32 PartsBefore = Parts.Num();
	// (Speed, tc.Speed.PlainMen: asked here, where the sets are made, and once a frame in Send; never for a man)
	PlainNow = LandClothPlain::Asked();
	const int32 PlainBefore = PlainSets, SetsBefore = SetsMade;
	if (TheaterSpeed::StraightCloth())
	{
		MakeReady(Men);
	}
	for (; SetsMade < Men.ClothSets(); ++SetsMade)
	{
		if (!MakeSet(Men, SetsMade))
		{
			SetsLost.Add(SetsMade);
			UE_LOG(LogTheater, Warning, TEXT("Land battle: the dressed men's set %d could not be made: its men are drawn as before"), SetsMade);
		}
	}
	if (PlainNow > 0 && SetsMade > SetsBefore)
	{
		UE_LOG(LogTheater, Display, TEXT("Land battle: the far dressed men's plainer body (tc.Speed.PlainMen %d): made for %d of the %d sets dressed now, %d of %d in all; %s"),
			PlainNow, PlainSets - PlainBefore, SetsMade - SetsBefore, PlainSets, SetsMade,
			PlainNow == 1 ? TEXT("worn under 26 of the window's lines tall") : TEXT("made, worn by no one (2)"));
	}
	for (int32 Man = FMath::Clamp(GrownTo, 0, Men.Count()); Man < Men.Count(); ++Man)
	{
		const int32 Finish = Men.Dressed(Man) ? Men.ClothOf(Man).Finish : -1;
		if (Finish >= 0)
		{
			MakeHat(Men, Men.ClothHeadSet(Men.ClothSet(Man)), Finish);
		}
	}
	GrownTo = Men.Count();
	Ready.Reset();
	if (Parts.Num() > PartsBefore)
	{
		UE_LOG(LogTheater, Display, TEXT("Land battle: the men dressed in cloth: %d sets, %d parts made now, %d in all, bones for %d men; %.0f ms"),
			Men.ClothSets(), Parts.Num() - PartsBefore, Parts.Num(), Lines, (FPlatformTime::Seconds() - Began) * 1000.0);
		// (Speed: where that time went. "the rest" is the men's colours and coordinates worked out, the hats' own and the bones.)
		const double AllMs = (FPlatformTime::Seconds() - Began) * 1000.0;
		const double DescribeMs = DressClock.Describe * 1000.0, BuildMs = DressClock.Build * 1000.0, PartMs = DressClock.Part * 1000.0, InkMs = DressClock.Ink * 1000.0;
		UE_LOG(LogTheater, Display, TEXT("Land battle: the dressed men's %d meshes (%d points, %d triangles) took %.0f ms laid into the engine's description and %.0f in the engine's build; the parts' components %.0f, the inks and their pictures %.0f, the rest %.0f"),
			DressClock.Meshes, DressClock.Points, DressClock.Triangles, DescribeMs, BuildMs, PartMs, InkMs, FMath::Max(0.0, AllMs - DescribeMs - BuildMs - PartMs - InkMs));
		if (DressClock.Straight > 0)
		{
			UE_LOG(LogTheater, Display, TEXT("Land battle: %d of those %d meshes were worked out and filled over the cores first (the first of those counts) and only finished on the game thread (the second): tc.Speed.StraightCloth"),
				DressClock.Straight, DressClock.Meshes);
		}
	}
	return SetsLost.Num() == 0;
}

void FLandCloth::MakeReady(const LandMen::Crowd& Men)
{
	// What MakeSet and MakeHat below will ask for, in their order.
	struct FAsked
	{
		int64 Id = 0;
		int32 Set = 0, Level = 0, Finish = -1;
		const LandMen::ClothLevel* Cloth = nullptr; // (none: a helmet)
	};
	TArray<FAsked> Asked;
	for (int32 Set = SetsMade; Set < Men.ClothSets(); ++Set)
	{
		const LandMen::Soldier* File = Men.ClothSetFile(Set);
		const LandMen::Cloth* Cloth = File ? File->Dressed.get() : nullptr;
		for (int32 Level = 0; Cloth && Level < Sizes; ++Level)
		{
			Asked.Add({ PartId(Set, Body, 0, Level, true), Set, Level, -1, &Cloth->Body[Level] });
			for (size_t Face = 0; Face < Cloth->Heads[Level].size(); ++Face)
			{
				Asked.Add({ PartId(Set, Head, static_cast<int32>(Face), Level, true), Set, Level, -1, &Cloth->Heads[Level][Face] });
			}
		}
	}
	TSet<int64> Hats;
	for (int32 Man = FMath::Clamp(GrownTo, 0, Men.Count()); Man < Men.Count(); ++Man)
	{
		const int32 Finish = Men.Dressed(Man) ? Men.ClothOf(Man).Finish : -1;
		const int32 Set = Finish >= 0 ? Men.ClothHeadSet(Men.ClothSet(Man)) : -1;
		bool bKnown = Finish < 0 || HatsTried.Contains(PartId(Set, Hat, Finish, 0, true));
		if (!bKnown)
		{
			Hats.Add(PartId(Set, Hat, Finish, 0, true), &bKnown);
		}
		for (int32 Level = 0; !bKnown && Level < Sizes; ++Level)
		{
			Asked.Add({ PartId(Set, Hat, Finish, Level, true), Set, Level, Finish, nullptr });
		}
	}
	if (Asked.Num() == 0)
	{
		return;
	}
	const FDressLap Lap(DressClock.Describe);
	TArray<FAhead> Made;
	Made.SetNum(Asked.Num());
	// (the crowd's files are read by all of them and written by none while the game thread waits here)
	ParallelFor(Asked.Num(), [&Asked, &Made, &Men, Metre = U](int32 Nth)
	{
		const FAsked& Of = Asked[Nth];
		FAhead& To = Made[Nth];
		FShape S;
		FHatShape Helmet;
		if (Of.Cloth ? ClothShape(Men, Of.Set, *Of.Cloth, Of.Level == Farthest, S) : HatShape(Men, Of.Set, Of.Finish, Of.Level, Helmet, S))
		{
			To.Filled = FilledOf(S, Metre, To.Triangles);
			To.Points = S.Points;
			To.Middle = Helmet.Middle;
		}
	}, EParallelForFlags::Unbalanced);
	Ready = MakeShared<FReady>();
	Ready->Meshes.Reserve(Asked.Num());
	for (int32 Nth = 0; Nth < Asked.Num(); ++Nth)
	{
		if (Made[Nth].Filled.IsValid())
		{
			Ready->Meshes.Add(Asked[Nth].Id, MoveTemp(Made[Nth]));
		}
	}
}

bool FLandCloth::MakeSet(const LandMen::Crowd& Men, int32 Set)
{
	const LandMen::Soldier* File = Men.ClothSetFile(Set);
	const LandMen::Cloth* Cloth = File ? File->Dressed.get() : nullptr;
	if (!Cloth)
	{
		return false;
	}
	const bool bThrown = !Cloth->Limbs.empty();
	for (int32 Level = 0; Level < Sizes; ++Level)
	{
		const bool bFar = Level == Farthest;
		UMaterialInstanceDynamic* PartInk = InkFor(*Cloth, Level);
		UStaticMesh* Mesh = PartInk ? ClothMesh(Owner.Get(), Men, Set, Cloth->Body[Level], bFar, bThrown, PartInk, U, Ready ? Ready->Of(PartId(Set, Body, 0, Level, true)) : nullptr) : nullptr;
		if (!Mesh)
		{
			return false;
		}
		Keep->Add(Mesh);
		PartOf.Add(PartId(Set, Body, 0, Level, true), AddPart(Mesh, PartInk, true, true));
		if (bFar)
		{
			PartOf.Add(PartId(Set, Body, 0, Level, false), AddPart(Mesh, PartInk, false, true));
		}
		for (size_t Face = 0; Face < Cloth->Heads[Level].size(); ++Face)
		{
			UStaticMesh* HeadMesh = ClothMesh(Owner.Get(), Men, Set, Cloth->Heads[Level][Face], bFar, bThrown, PartInk, U,
				Ready ? Ready->Of(PartId(Set, Head, static_cast<int32>(Face), Level, true)) : nullptr);
			if (!HeadMesh)
			{
				return false;
			}
			Keep->Add(HeadMesh);
			PartOf.Add(PartId(Set, Head, static_cast<int32>(Face), Level, true), AddPart(HeadMesh, PartInk, true, true));
		}
	}
	// (Speed, tc.Speed.PlainMen, 0 as it comes and then none of this: the farthest size's plainer body, Battle/LandClothPlain.h,
	// made from the level just laid and kept as a size past the last, with and without a shadow as the farthest is. A set
	// that gets none, a gore twin's or one with too little to gain, has no such part and its men wear the farthest size.)
	if (PlainNow > 0)
	{
		LandMen::ClothLevel Plainer;
		LandClothPlain::Tally Made;
		UMaterialInstanceDynamic* FarPartInk = InkFor(*Cloth, Farthest);
		UStaticMesh* PlainMesh = FarPartInk && LandClothPlain::Make(*Cloth, Cloth->Body[Farthest], Plainer, &Made)
			? ClothMesh(Owner.Get(), Men, Set, Plainer, true, bThrown, FarPartInk, U, nullptr) : nullptr;
		if (PlainMesh)
		{
			Keep->Add(PlainMesh);
			PartOf.Add(PartId(Set, Body, 0, Sizes, true), AddPart(PlainMesh, FarPartInk, true, true));
			PartOf.Add(PartId(Set, Body, 0, Sizes, false), AddPart(PlainMesh, FarPartInk, false, true));
			++PlainSets;
			UE_LOG(LogTheater, Display, TEXT("Land battle: the dressed men's set %d (%s): a plainer far body of %d points for %d, %d triangles for %d (%d pieces, %d in the finer cells, %d left as they were)"),
				Set, UTF8_TO_TCHAR(File->Name.c_str()), Made.Points, Made.FromPoints, Made.Triangles, Made.FromTriangles, Made.Regions, Made.Halved, Made.Left);
		}
		else
		{
			UE_LOG(LogTheater, Display, TEXT("Land battle: the dressed men's set %d (%s): no plainer far body (%s), its far men as before: %d points, %d triangles"),
				Set, UTF8_TO_TCHAR(File->Name.c_str()), bThrown ? TEXT("men torn by a shell keep theirs") : TEXT("too little to gain, or it could not be made"),
				Cloth->Body[Farthest].Points, static_cast<int32>(Cloth->Body[Farthest].Triangles.size() / 3));
		}
	}
	return true;
}

bool FLandCloth::MakeHat(const LandMen::Crowd& Men, int32 Set, int32 Finish)
{
	bool bTried = false;
	HatsTried.Add(PartId(Set, Hat, Finish, 0, true), &bTried);
	if (bTried)
	{
		return true;
	}
	bool bAll = true;
	for (int32 Level = 0; Level < Sizes; ++Level)
	{
		FAhead* Filled = Ready ? Ready->Of(PartId(Set, Hat, Finish, Level, true)) : nullptr;
		UStaticMesh* Mesh = AheadMesh(Owner.Get(), Filled, Ink.Get());
		FVector Middle = Filled ? Filled->Middle : FVector::ZeroVector;
		if (!Mesh)
		{
			FHatShape From;
			FShape S;
			if (!HatShape(Men, Set, Finish, Level, From, S))
			{
				bAll = false;
				continue;
			}
			Mesh = MeshOf(Owner.Get(), S, Ink.Get(), U);
			Middle = From.Middle;
		}
		if (!Mesh)
		{
			bAll = false;
			continue;
		}
		Keep->Add(Mesh);
		for (const bool bShade : { true, false })
		{
			if (!bShade && Level != Farthest)
			{
				continue;
			}
			const int32 Part = AddPart(Mesh, Ink.Get(), bShade, false);
			if (Part >= 0)
			{
				Parts[Part].Middle = Middle;
			}
			PartOf.Add(PartId(Set, Hat, Finish, Level, bShade), Part);
		}
	}
	return bAll;
}

int32 FLandCloth::AddPart(UStaticMesh* Mesh, UMaterialInterface* PartInk, bool bShade, bool bOwn)
{
	AActor* Scene = Owner.Get();
	if (!Mesh || !PartInk || !Scene)
	{
		return -1;
	}
	const FDressLap PartLap(DressClock.Part);
	UInstancedStaticMeshComponent* Copies = NewObject<UInstancedStaticMeshComponent>(Scene,
		MakeUniqueObjectName(Scene, UInstancedStaticMeshComponent::StaticClass(), FName(TEXT("LandCloth"))));
	if (USceneComponent* On = Parent.Get())
	{
		Copies->SetupAttachment(On);
	}
	Copies->SetStaticMesh(Mesh);
	Copies->SetMaterial(0, PartInk);
	Copies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copies->SetCanEverAffectNavigation(false);
	Copies->SetCastShadow(bShade);
	if (bOwn)
	{
		Copies->SetNumCustomDataFloats(LandClothPack::Numbers);
	}
	// (as FLandVat's: swap-removal, each instance's place a frame before kept, hidden until a man is placed in it)
	Copies->SetRemoveSwap();
	Copies->SetMobility(EComponentMobility::Movable);
	Copies->SetHasPerInstancePrevTransforms(true);
	Copies->SetVisibility(false);
	Copies->RegisterComponent();
	Keep->Add(Copies);
	FPart& Part = Parts.AddDefaulted_GetRef();
	Part.Copies = Copies;
	Part.bOwn = bOwn;
	return Parts.Num() - 1;
}

bool FLandCloth::Place(const LandMen::Crowd& Men, int32 Man, const FTransform& At, double Pixels, bool bShade)
{
	const int32 Set = Men.ClothSet(Man);
	if (!Drawn.IsValidIndex(Man) || Set < 0 || Set >= SetsMade || SetsLost.Contains(Set) || !Bones.IsValid())
	{
		return false;
	}
	const LandMen::Soldier* File = Men.ClothSetFile(Set);
	const LandMen::Cloth* Cloth = File ? File->Dressed.get() : nullptr;
	const LandMen::Xform* Model = Men.ModelOf(Man);
	const int32 Line = LandClothPack::LineOf(Man);
	if (!Cloth || !Model || Line >= Lines)
	{
		return false;
	}
	FMan& M = Drawn[Man];
	const int32 Level = LandClothPack::LevelOf(Pixels, M.Level, DrawnShare);
	const bool bDark = Level < Farthest || bShade;
	// (Speed, tc.Speed.PlainMen 1: a man of the farthest size and small enough wears the set's plainer body where it has
	// one, the size past the last. One look into the parts for him as before; a second only where bodies were made and his
	// set has none, a gore twin's.)
	M.bPlain = PlainNow == 1 && PlainSets > 0 && Level == Farthest && LandClothPlain::Past(Pixels, M.bPlain);
	const int32* Part = M.bPlain ? PartOf.Find(PartId(Set, Body, 0, Sizes, bDark)) : nullptr;
	if (Part && *Part >= 0)
	{
		++ToldPlain;
	}
	else
	{
		M.bPlain = false;
		Part = PartOf.Find(PartId(Set, Body, 0, Level, bDark));
	}
	if (!Part || *Part < 0)
	{
		return false;
	}
	M.Level = Level;
	++ToldAt[Level];
	// His bones: posed again, or gone on toward the pose he has (LandClothPack::Step). One out of sight a while begins anew.
	if (M.Seen != Frame && M.Seen + 1 != Frame)
	{
		M.Gone.bLive = false;
	}
	M.Seen = Frame;
	float* Texels = Cells.data() + static_cast<size_t>(Line) * LineFloats;
	const int32 BoneCount = static_cast<int32>(File->Bones.size());
	if (LandClothPack::Step(M.Gone, Model, BoneCount, Men.PoseNo(Man), Men.HeldFor(Man), Texels))
	{
		Marked[static_cast<size_t>(Line)] = 1;
	}
	const LandMen::Crowd::ClothMan& Who = Men.ClothOf(Man);
	const float Now[LandClothPack::Numbers] = { static_cast<float>(Line * 2 + M.Gone.Half), M.Gone.W, M.Gone.Before, static_cast<float>(Who.Kit),
		Who.Bleach, Who.Dirt, LandClothPack::PackTone(Who.Tone), LandClothPack::PackTone(Who.Skin) };
	const bool bNumbers = FMemory::Memcmp(M.Data, Now, sizeof(Now)) != 0;
	FMemory::Memcpy(M.Data, Now, sizeof(Now));
	Put(Man, Body, *Part, At, bNumbers);
	// (a gore twin's men keep their own file's heads and helmets)
	const int32 HeadSet = Men.ClothHeadSet(Set);
	const LandMen::Soldier* HeadFile = Men.ClothSetFile(HeadSet);
	const int32 Faces = HeadFile && HeadFile->Dressed ? static_cast<int32>(HeadFile->Dressed->Heads[Level].size()) : 0;
	const int32* Face = Faces > 0 ? PartOf.Find(PartId(HeadSet, Head, FMath::Clamp(Who.Face, 0, Faces - 1), Level, true)) : nullptr;
	if (Face && *Face >= 0)
	{
		Put(Man, Head, *Face, At, bNumbers);
	}
	else
	{
		Drop(Man, Head);
	}
	const int32* Worn = Who.Finish >= 0 && Cloth->Head >= 0 && Cloth->Head < BoneCount ? PartOf.Find(PartId(HeadSet, Hat, Who.Finish, Level, bDark)) : nullptr;
	if (Worn && *Worn >= 0)
	{
		// (a helmet is stiff: his head's turn as he is shown now, his build as one size, its middle where his head carries it)
		const LandMen::Xform X = LandClothPack::Shown(M.Gone, Texels, Cloth->Head);
		const FVector Mid = Parts[*Worn].Middle;
		const FVector Size(FMath::Max(0.1f, Who.Size[0]), FMath::Max(0.1f, Who.Size[1]), FMath::Max(0.1f, Who.Size[2]));
		const auto Column = [&X, &Size](int32 C) { return FVector(X.R[C] / Size.X, X.R[3 + C] / Size.Y, X.R[6 + C] / Size.Z); };
		FTransform On(FMatrix(Column(0), Column(1), Column(2), FVector::ZeroVector));
		const double One = (Size.X + Size.Y + Size.Z) / 3.0;
		On.SetScale3D(FVector(One));
		const FVector Carried(X.R[0] * Mid.X + X.R[1] * Mid.Y + X.R[2] * Mid.Z + X.T[0], X.R[3] * Mid.X + X.R[4] * Mid.Y + X.R[5] * Mid.Z + X.T[1],
			X.R[6] * Mid.X + X.R[7] * Mid.Y + X.R[8] * Mid.Z + X.T[2]);
		On.SetLocation((Carried - On.TransformVector(Mid)) * U);
		Put(Man, Hat, *Worn, On * At, false);
	}
	else
	{
		Drop(Man, Hat);
	}
	return true;
}

void FLandCloth::Put(int32 Man, int32 Piece, int32 Wanted, const FTransform& At, bool bNumbers)
{
	FMan& M = Drawn[Man];
	FPlace& Here = M.On[Piece];
	FPart& P = Parts[Wanted];
	UInstancedStaticMeshComponent* Copies = P.Copies.Get();
	if (!Copies)
	{
		Drop(Man, Piece);
		return;
	}
	const TArrayView<const float> Own(M.Data, LandClothPack::Numbers);
	if (Here.Part != Wanted || Here.Slot < 0)
	{
		// (a new part: his old place given back, the one after this part's last man taken, with no move)
		Drop(Man, Piece);
		Here.Slot = P.Holder.Add(Man * Pieces + Piece);
		if (Here.Slot < Copies->GetInstanceCount())
		{
			SetPlace(Copies, Here.Slot, At, At);
		}
		else
		{
			const int32 Added = Copies->AddInstance(At, false);
			ensureMsgf(Added == Here.Slot, TEXT("LandCloth: a part's instance %d added for its place %d"), Added, Here.Slot);
		}
		if (P.bOwn)
		{
			Copies->SetCustomData(Here.Slot, Own, false);
		}
		Here.Part = Wanted;
		Here.At = Here.Before = At;
		Here.Moved = 0;
		P.bDirty = true;
		return;
	}
	if (!Here.At.Equals(At, 1e-3))
	{
		SetPlace(Copies, Here.Slot, At, Here.At);
		Here.Before = Here.At;
		Here.At = At;
		if (Here.Moved != Frame)
		{
			Here.Moved = Frame;
			MovingNow.Add(Man * Pieces + Piece);
		}
		P.bDirty = true;
	}
	if (P.bOwn && bNumbers)
	{
		Copies->SetCustomData(Here.Slot, Own, false);
		P.bDirty = true;
	}
}

void FLandCloth::Drop(int32 Man, int32 Piece)
{
	FPlace& Here = Drawn[Man].On[Piece];
	if (Parts.IsValidIndex(Here.Part) && Here.Slot >= 0)
	{
		// (kept packed: the part's last man moved into his place, with his own move; Send removes the places past the last)
		FPart& P = Parts[Here.Part];
		const int32 LastSlot = P.Holder.Num() - 1;
		if (Here.Slot < LastSlot)
		{
			const int32 Moved = P.Holder[LastSlot];
			FMan& Other = Drawn[Moved / Pieces];
			FPlace& There = Other.On[Moved % Pieces];
			if (UInstancedStaticMeshComponent* Copies = P.Copies.Get())
			{
				SetPlace(Copies, Here.Slot, There.At, There.Before);
				if (P.bOwn)
				{
					Copies->SetCustomData(Here.Slot, TArrayView<const float>(Other.Data, LandClothPack::Numbers), false);
				}
			}
			P.Holder[Here.Slot] = Moved;
			There.Slot = Here.Slot;
		}
		if (LastSlot >= 0)
		{
			P.Holder.Pop(EAllowShrinking::No);
		}
		P.bDirty = true;
	}
	Here.Part = Here.Slot = -1;
	Here.Moved = 0;
}

void FLandCloth::SetPlace(UInstancedStaticMeshComponent* Copies, int32 Slot, const FTransform& At, const FTransform& Before)
{
	OneAt[0] = At;
	OneBefore[0] = Before;
	Copies->BatchUpdateInstancesTransforms(Slot, OneAt, OneBefore, false, false, false);
}

void FLandCloth::Out(int32 Man)
{
	if (!Drawn.IsValidIndex(Man))
	{
		return;
	}
	for (int32 Piece = 0; Piece < Pieces; ++Piece)
	{
		Drop(Man, Piece);
	}
	Drawn[Man].Level = -1;
	Drawn[Man].Gone.bLive = false;
}

void FLandCloth::OutAll()
{
	for (int32 Man = 0; Man < Drawn.Num(); ++Man)
	{
		Out(Man);
	}
}

void FLandCloth::SendBones()
{
	UTexture2D* Picture = Bones.Get();
	LandClothPack::Runs(Marked, ToSend);
	if (!Picture || ToSend.empty())
	{
		return;
	}
	int32 Rows = 0;
	for (const std::pair<int, int>& Run : ToSend)
	{
		Rows += Run.second;
	}
	// (a copy for the drawing thread, the runs one under another, freed when they are on the card)
	const int32 Count = static_cast<int32>(ToSend.size());
	const size_t Each = static_cast<size_t>(LineFloats);
	float* Copy = static_cast<float*>(FMemory::Malloc(static_cast<size_t>(Rows) * Each * sizeof(float)));
	FUpdateTextureRegion2D* Regions = new FUpdateTextureRegion2D[Count];
	int32 Row = 0;
	for (int32 K = 0; K < Count; ++K)
	{
		const std::pair<int, int>& Run = ToSend[static_cast<size_t>(K)];
		FMemory::Memcpy(Copy + static_cast<size_t>(Row) * Each, Cells.data() + static_cast<size_t>(Run.first) * Each, static_cast<size_t>(Run.second) * Each * sizeof(float));
		Regions[K] = FUpdateTextureRegion2D(0, static_cast<uint32>(Run.first), 0, Row, LandClothPack::Wide, static_cast<uint32>(Run.second));
		Row += Run.second;
	}
	Picture->UpdateTextureRegions(0, static_cast<uint32>(Count), Regions, static_cast<uint32>(Each * sizeof(float)), 4 * sizeof(float), reinterpret_cast<uint8*>(Copy),
		[](uint8* Data, const FUpdateTextureRegion2D* Sent)
		{
			FMemory::Free(Data);
			delete[] Sent;
		});
	ToldLines += Rows;
	ToldRuns += Count;
}

void FLandCloth::Send()
{
	// (one sent moving the frame before and not this one: stopped. His place a frame before is made his place now, once, or
	// he would be drawn smeared along his last step)
	for (const int32 Entry : MovingBefore)
	{
		const int32 Man = Entry / Pieces;
		if (!Drawn.IsValidIndex(Man))
		{
			continue;
		}
		FPlace& Here = Drawn[Man].On[Entry % Pieces];
		if (Here.Moved == 0 || Here.Moved == Frame || !Parts.IsValidIndex(Here.Part) || Here.Slot < 0)
		{
			continue;
		}
		Here.Moved = 0;
		Here.Before = Here.At;
		FPart& P = Parts[Here.Part];
		UInstancedStaticMeshComponent* Copies = P.Copies.Get();
		if (Copies && Here.Slot < Copies->GetInstanceCount())
		{
			SetPlace(Copies, Here.Slot, Here.At, Here.At);
			P.bDirty = true;
		}
	}
	Swap(MovingBefore, MovingNow);
	MovingNow.Reset();
	SendBones();
	for (FPart& P : Parts)
	{
		UInstancedStaticMeshComponent* Copies = P.bDirty ? P.Copies.Get() : nullptr;
		if (Copies)
		{
			const int32 Engine = Copies->GetInstanceCount();
			if (Engine > P.Holder.Num())
			{
				TArray<int32> Left;
				Left.Reserve(Engine - P.Holder.Num());
				for (int32 Slot = Engine - 1; Slot >= P.Holder.Num(); --Slot)
				{
					Left.Add(Slot);
				}
				Copies->RemoveInstances(Left, true);
			}
			Copies->SetVisibility(P.Holder.Num() > 0);
			Copies->MarkRenderInstancesDirty();
		}
		P.bDirty = false;
	}
	++ToldFrames;
	++Frame;
	if (Frame < 2)
	{
		Frame = 2;
	}
	// (Speed, tc.Speed.PlainMen: asked once a frame, here after the men are placed, for the next frame's)
	PlainNow = LandClothPlain::Asked();
}

FString FLandCloth::Told()
{
	const double Frames = static_cast<double>(FMath::Max<int64>(1, ToldFrames));
	FString Said = FString::Printf(TEXT("dressed men a frame, near to far: %.0f, %.0f, %.0f, %.0f; bones sent for %.0f lines in %.0f runs"),
		ToldAt[0] / Frames, ToldAt[1] / Frames, ToldAt[2] / Frames, ToldAt[3] / Frames, ToldLines / Frames, ToldRuns / Frames);
	// (Speed, tc.Speed.PlainMen: with 0 the line is as it was to the letter; else how many of the farthest wore the plainer body)
	if (PlainNow > 0 || ToldPlain > 0)
	{
		Said += FString::Printf(TEXT("; of the farthest %.0f a frame in the plainer body (tc.Speed.PlainMen %d)"), ToldPlain / Frames, PlainNow);
	}
	ToldPlain = 0;
	ToldFrames = ToldLines = ToldRuns = 0;
	for (int64& Each : ToldAt)
	{
		Each = 0;
	}
	return Said;
}
