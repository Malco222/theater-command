#include "Battle/ShipCrew.h"

#include "Battle/LandMen.h"
#include "Battle/LandVatPack.h"
#include "Battle/SeaDeckEye.h"
#include "Battle/SeaSailors.h"
#include "Campaign/TheaterSpeed.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "StaticMeshAttributes.h"
#include "TextureResource.h"
#include "TheaterCommand.h"
#include "UObject/UObjectGlobals.h"

#include <algorithm>
#include <atomic>
#include <string>

namespace ShipCrewParts
{
	/** What an instance carries for M_LandCrowd: two poses and the second's share, the same a frame before, his face's tone. */
	constexpr int32 Carries = 9;

	static FString MenFolder()
	{
		return FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Soldiers");
	}

	static FString SailorFile(const std::string& File)
	{
		return MenFolder() / FString::Printf(TEXT("soldier_%s_sailor.json"), UTF8_TO_TCHAR(File.c_str()));
	}

	static bool ReadText(const FString& Path, std::string& Out)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
		{
			return false;
		}
		Out.assign(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num()));
		return true;
	}

	/** Points in metres (x ahead, y to the right, z up, as Unreal has them), their facings, colours (sRGB, three bytes a point)
	 * and triangles as one mesh on Ink. Skin: which points are skin, for a man of M_LandCrowd, whose second texture coordinate
	 * says each point's number; null for a plain thing. */
	static UStaticMesh* MeshOf(UObject* Owner, const std::vector<float>& At, const std::vector<float>& Facing, const std::vector<uint8_t>& Rgb,
		const std::vector<uint32_t>& Triangles, const std::vector<uint8_t>* Paint, UMaterialInterface* Ink, double U)
	{
		const int32 Count = static_cast<int32>(At.size() / 3);
		if (!Owner || !Ink || Count <= 0 || Facing.size() != At.size() || Rgb.size() != At.size() || Triangles.empty())
		{
			return nullptr;
		}
		FMeshDescription D;
		FStaticMeshAttributes Attributes(D);
		Attributes.Register();
		auto Positions = Attributes.GetVertexPositions();
		auto Normals = Attributes.GetVertexInstanceNormals();
		auto Tangents = Attributes.GetVertexInstanceTangents();
		auto Signs = Attributes.GetVertexInstanceBinormalSigns();
		auto Colours = Attributes.GetVertexInstanceColors();
		auto Uvs = Attributes.GetVertexInstanceUVs();
		Uvs.SetNumChannels(Paint ? 2 : 1);
		const FPolygonGroupID Group = D.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Ink");
		D.ReserveNewVertices(Count);
		D.ReserveNewVertexInstances(Count);
		D.ReserveNewTriangles(static_cast<int32>(Triangles.size() / 3));
		TArray<FVertexInstanceID> Corners;
		Corners.SetNum(Count);
		for (int32 I = 0; I < Count; ++I)
		{
			const size_t K = static_cast<size_t>(I) * 3;
			const FVertexID Vertex = D.CreateVertex();
			Positions[Vertex] = FVector3f(static_cast<float>(At[K] * U), static_cast<float>(At[K + 1] * U), static_cast<float>(At[K + 2] * U));
			const FVertexInstanceID Corner = D.CreateVertexInstance(Vertex);
			const FVector3f Normal = FVector3f(Facing[K], Facing[K + 1], Facing[K + 2]).GetSafeNormal(1e-6f, FVector3f::UpVector);
			Normals[Corner] = Normal;
			// (no normal map: any way across the facing will do; a posed man's facing is his ink's own)
			const FVector3f Across = FMath::Abs(Normal.Z) < 0.9f ? FVector3f::UpVector : FVector3f::ForwardVector;
			Tangents[Corner] = FVector3f::CrossProduct(Across, Normal).GetSafeNormal(1e-6f, FVector3f::ForwardVector);
			Signs[Corner] = 1.0f;
			Colours[Corner] = FVector4f(FLinearColor(FColor(Rgb[K], Rgb[K + 1], Rgb[K + 2], 255)));
			const bool bSkin = Paint && (*Paint)[static_cast<size_t>(I)] == SeaSailors::Skin;
			Uvs.Set(Corner, 0, FVector2f(bSkin ? 1.0f : 0.0f, 0.0f));
			if (Paint)
			{
				Uvs.Set(Corner, 1, FVector2f(static_cast<float>(I), 0.0f));
			}
			Corners[I] = Corner;
		}
		for (size_t K = 0; K + 2 < Triangles.size(); K += 3)
		{
			const uint32_t A = Triangles[K], B = Triangles[K + 1], C = Triangles[K + 2];
			if (A >= static_cast<uint32_t>(Count) || B >= static_cast<uint32_t>(Count) || C >= static_cast<uint32_t>(Count))
			{
				return nullptr;
			}
			const FVertexInstanceID Three[3] = { Corners[static_cast<int32>(A)], Corners[static_cast<int32>(B)], Corners[static_cast<int32>(C)] };
			D.CreateTriangle(Group, TArrayView<const FVertexInstanceID>(Three, 3));
		}
		UStaticMesh* Made = NewObject<UStaticMesh>(Owner, MakeUniqueObjectName(Owner, UStaticMesh::StaticClass(), FName(TEXT("ShipCrewMesh"))));
		Made->GetStaticMaterials().Add(FStaticMaterial(Ink, TEXT("Ink")));
		TArray<const FMeshDescription*> Levels;
		Levels.Add(&D);
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bMarkPackageDirty = false;
		Params.bBuildSimpleCollision = false;
		Params.bCommitMeshDescription = false;
		Params.bFastBuild = true;
		Made->BuildFromMeshDescriptions(Levels, Params);
		return Made;
	}
}

/** One navy's body: read, posed and packed on a thread of its own, then handed to the card a size at a time. */
struct FShipCrews::FBody
{
	std::string File, Helmet;
	double U = 100.0;
	ShipCrew::Body Men;
	LandVatPack::Packed Pictures[ShipCrew::Sizes];
	std::vector<float> RestAt[ShipCrew::Sizes], RestFacing[ShipCrew::Sizes];
	std::string Error;
	double Seconds = 0.0;
	bool bGood = false;
	std::atomic<bool> bDone{ false };
	TFuture<void> Thread;
	// (the game thread's)
	bool bTold = false;
	bool bTried[ShipCrew::Sizes] = {};
	UMaterialInstanceDynamic* Inks[ShipCrew::Sizes] = {}; // (held by Kept)
	/** The same navy's men in cloth, read after these; null where it has none. */
	std::shared_ptr<FCloth> Cloth;

	/** Any thread; touches nothing but itself. */
	void Run()
	{
		const double Began = FPlatformTime::Seconds();
		LandMen::Soldier Sailor;
		bGood = Read(Sailor);
		Seconds = FPlatformTime::Seconds() - Began;
		bDone.store(true, std::memory_order_release);
		if (bGood && Cloth)
		{
			ReadCloth(*Cloth, Sailor);
		}
	}

private:
	bool Read(LandMen::Soldier& Sailor)
	{
		std::string Text, Helmets;
		if (!ShipCrewParts::ReadText(ShipCrewParts::SailorFile(File), Text) || !ShipCrewParts::ReadText(ShipCrewParts::MenFolder() / TEXT("sailor_helmets.json"), Helmets))
		{
			Error = "a file is missing";
			return false;
		}
		if (!Sailor.Load(Text, Error) || !Men.Make(Sailor, Helmets, Helmet, Error))
		{
			return false;
		}
		const int Poses = ShipCrew::AllPoses();
		for (int Z = 0; Z < ShipCrew::Sizes; ++Z)
		{
			const ShipCrew::Size How = static_cast<ShipCrew::Size>(Z);
			const int Points = Men.Of(How).Points;
			if (!LandVatPack::Pack(Men.At(How), Men.Facing(How), std::vector<bool>(static_cast<size_t>(Poses), true), Points, Poses, U, Pictures[Z]))
			{
				Error = "a size of him has too many points for a picture of his poses";
				return false;
			}
			const std::ptrdiff_t From = static_cast<std::ptrdiff_t>(Pictures[Z].Rest) * Points * 3, To = From + static_cast<std::ptrdiff_t>(Points) * 3;
			RestAt[Z].assign(Men.At(How).begin() + From, Men.At(How).begin() + To);
			RestFacing[Z].assign(Men.Facing(How).begin() + From, Men.Facing(How).begin() + To);
		}
		Men.Forget();
		return true;
	}
};

FShipCrews::FShipCrews(AActor* InOwner, USceneComponent* InParent, double InUnitsPerMetre, bool bInWhites, bool bInAtOnce, bool bOwnWater,
	TArray<TObjectPtr<UObject>>& InKept)
	: Owner(InOwner)
	, Parent(InParent)
	, U(FMath::Max(InUnitsPerMetre, 0.001))
	, bWhites(bInWhites)
	, bAtOnce(bInAtOnce)
	, Kept(InKept)
{
	Fleet.bOwnWater = bOwnWater;
	CrowdInk = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_LandCrowd.M_LandCrowd"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_MapSurface.M_MapSurface"));
	if (!CrowdInk || !Surface || !InOwner)
	{
		UE_LOG(LogTheater, Warning, TEXT("Ships' crews: M_LandCrowd is missing (Tools/build_content.py makes it, TC_REBUILD=M_LandCrowd): the ships keep their still figures."));
		return;
	}
	Kept.AddUnique(CrowdInk);
	// (cloth and skin at sea, damp: the ink the sea battle draws the men in the water with)
	PlainInk = UMaterialInstanceDynamic::Create(Surface, InOwner);
	PlainInk->SetScalarParameterValue(TEXT("Roughness"), 0.42f);
	PlainInk->SetScalarParameterValue(TEXT("Specular"), 0.5f);
	PlainInk->SetScalarParameterValue(TEXT("Grain"), 0.1f);
	PlainInk->SetScalarParameterValue(TEXT("Tooth"), 0.0f);
	Kept.Add(PlainInk);
	ReadyCloth();
}

FShipCrews::~FShipCrews()
{
	for (TPair<FString, TUniquePtr<FBody>>& Each : Bodies)
	{
		if (Each.Value->Thread.IsValid())
		{
			Each.Value->Thread.Wait(); // (a navy still being read is read to its end, and dropped)
		}
	}
}

bool FShipCrews::Figures(const FString& FineName, std::vector<std::pair<uint32_t, uint32_t>>& OutRuns, uint32_t& OutNearPoints) const
{
	const FFile* File = Files.Find(FineName);
	if (!File || !File->Her)
	{
		return false;
	}
	OutRuns = File->Runs;
	OutNearPoints = File->NearPoints;
	return true;
}

const SeaDeckEye::Shape* FShipCrews::Beside(const FString& FineName, const ShipDecks::Grid& Decks)
{
	FFile* File = Files.Find(FineName);
	if (!File || !File->Her)
	{
		return nullptr;
	}
	if (!File->Beside)
	{
		File->Beside = std::make_shared<const SeaDeckEye::Shape>(SeaDeckEye::ShapeOf(*File->Her, Decks));
	}
	return File->Beside.get();
}

bool FShipCrews::Lay(int32 Id, const FString& FineName, const ShipDecks::Grid& Decks, const FString& Class, const FString& Nation, const TArray<FVector>& Manned)
{
	if (!IsReady())
	{
		return false;
	}
	FFile* File = Files.Find(FineName);
	if (!File)
	{
		File = &Files.Add(FineName);
		std::string Text, Error;
		ShipCrew::Plan Read;
		if (!ShipCrewParts::ReadText(FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Ships") / TEXT("Crew") / (FineName + TEXT(".json")), Text)
			|| !ShipCrew::ReadPlan(Text, Decks, Read, Error))
		{
			UE_LOG(LogTheater, Warning, TEXT("Ships' crews: none for %s (%s): her figures stay as they are."), *FineName,
				Error.empty() ? TEXT("no crew file") : UTF8_TO_TCHAR(Error.c_str()));
			return false;
		}
		for (const ShipCrew::Post& Post : Read.Posts)
		{
			if (Post.Points > 0)
			{
				File->Runs.emplace_back(Post.FirstPoint, Post.Points);
			}
		}
		File->NearPoints = Read.NearPoints;
		if (Fleet.bStations && (!ShipCrewParts::ReadText(FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Ships") / TEXT("Stations") / (FineName + TEXT(".json")), Text)
			|| !ShipCrew::ReadStations(Text, Read.NearPoints, Read.Posts.size(), Read.Gong, Error)))
		{
			UE_LOG(LogTheater, Warning, TEXT("Ships' crews: no stations for %s (%s): all of hers are at their posts from the start."), *FineName,
				Error.empty() ? TEXT("no file") : UTF8_TO_TCHAR(Error.c_str()));
		}
		// (every ship of a name is of a class, so what the scene mans on one it mans on all)
		std::vector<uint8_t> Stays;
		Stays.reserve(Read.Posts.size());
		for (const ShipCrew::Post& Post : Read.Posts)
		{
			Stays.push_back(Post.For != ShipCrew::Job::Gunner || !Manned.ContainsByPredicate([&Post](const FVector& Gun)
			{
				return FVector2D(Post.At.X - Gun.X, Post.At.Y - Gun.Y).Size() < 6.5 && FMath::Abs(Post.At.Z - Gun.Z) < 3.0;
			}));
		}
		ShipCrew::Keep(Read, Stays);
		File->Her = std::make_shared<const ShipCrew::Plan>(std::move(Read));
	}
	if (!File->Her)
	{
		return false;
	}
	const std::string Navy(TCHAR_TO_UTF8(*Nation));
	if (!FPaths::FileExists(ShipCrewParts::SailorFile(ShipCrew::FileOf(Navy))))
	{
		return false;
	}
	const int32 Kind = Fleet.KindOf(Navy, Class == TEXT("cv"), bWhites);
	BodyOf(Kind);
	bAllMade = false;
	Fleet.Lay(Id, File->Her, Kind, static_cast<uint32_t>(Id) * 2654435761u);
	return true;
}

FShipCrews::FBody* FShipCrews::BodyOf(int32 Kind)
{
	const ShipCrew::Kind& Navy = Fleet.Kinds()[static_cast<size_t>(Kind)];
	const FString Key = FString::Printf(TEXT("%s|%s"), UTF8_TO_TCHAR(Navy.File.c_str()), UTF8_TO_TCHAR(Navy.Helmet.c_str()));
	if (const TUniquePtr<FBody>* Known = Bodies.Find(Key))
	{
		return Known->Get();
	}
	FBody* Made = Bodies.Add(Key, MakeUnique<FBody>()).Get();
	Made->File = Navy.File;
	Made->Helmet = Navy.Helmet;
	Made->U = U;
	Made->Cloth = StartCloth(Navy.File);
	if (bAtOnce)
	{
		Made->Run();
	}
	else
	{
		// (at the lowest priority, as the ships' own near meshes: the destructor waits for it)
		Made->Thread = TheaterSpeed::ModelAside(FMath::Max(TheaterSpeed::QuietModel(), 3), [Made]()
		{
			Made->Run();
		});
	}
	return Made;
}

bool FShipCrews::MakePicture(FBody& Of, int32 Size)
{
	const LandVatPack::Packed& Packed = Of.Pictures[Size];
	UTexture2D* Picture = UTexture2D::CreateTransient(Packed.Width, Packed.Height, PF_FloatRGBA);
	if (!Picture || !Picture->GetPlatformData() || Picture->GetPlatformData()->Mips.Num() == 0)
	{
		return false;
	}
	Picture->CompressionSettings = TC_HDR;
	Picture->SRGB = false;
	Picture->Filter = TF_Nearest;
	Picture->AddressX = TA_Clamp;
	Picture->AddressY = TA_Clamp;
	Picture->NeverStream = true;
	FTexture2DMipMap& Mip = Picture->GetPlatformData()->Mips[0];
	const int64 Bytes = static_cast<int64>(Packed.Texels.size()) * static_cast<int64>(sizeof(uint16));
	Mip.BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(Mip.BulkData.Realloc(Bytes), Packed.Texels.data(), Bytes);
	Mip.BulkData.Unlock();
	PictureBytes += static_cast<double>(Bytes);
	Picture->UpdateResource();
	Kept.Add(Picture);
	UMaterialInstanceDynamic* Ink = UMaterialInstanceDynamic::Create(CrowdInk, Owner.Get());
	if (!Ink)
	{
		return false;
	}
	Ink->CopyParameterOverrides(PlainInk);
	Ink->SetTextureParameterValue(TEXT("Poses"), Picture);
	Ink->SetScalarParameterValue(TEXT("Columns"), static_cast<float>(Packed.Width));
	Ink->SetScalarParameterValue(TEXT("Rows"), static_cast<float>(Packed.Height));
	Ink->SetScalarParameterValue(TEXT("PoseCount"), static_cast<float>(Packed.Poses));
	Kept.Add(Ink);
	Of.Inks[Size] = Ink;
	std::vector<uint16_t>().swap(Of.Pictures[Size].Texels); // (the card's now)
	return true;
}

bool FShipCrews::MakePart(FBody& Of, int32 Key, FPart& Part)
{
	const int32 Size = Key & 3, Look = (Key >> 2) & 63;
	const ShipCrew::Kind& Navy = Fleet.Kinds()[static_cast<size_t>(Key >> 8)];
	std::vector<uint32_t> Triangles;
	std::vector<uint8_t> Rgb;
	const ShipCrew::Size How = static_cast<ShipCrew::Size>(Size);
	if (Look == HeldAlone)
	{
		Of.Men.HeldOnly(How, Triangles, Rgb);
	}
	else
	{
		Of.Men.Dressed(How, Navy.Looks[static_cast<size_t>(Look)], Triangles, Rgb);
	}
	UStaticMesh* Mesh = ShipCrewParts::MeshOf(Owner.Get(), Of.RestAt[Size], Of.RestFacing[Size], Rgb, Triangles, &Of.Men.Of(How).Paint, Of.Inks[Size], U);
	if (!Mesh)
	{
		return false;
	}
	// (the box at rest grown to hold every pose, and a centimetre for the halfs' rounding: the card leaves out an instance by it)
	const LandVatPack::Packed& Packed = Of.Pictures[Size];
	FVector Over, Under;
	for (int32 A = 0; A < 3; ++A)
	{
		Over[A] = FMath::Max(0.0f, Packed.AllHi[A] - Packed.RestHi[A]) + 1.0f;
		Under[A] = FMath::Max(0.0f, Packed.RestLo[A] - Packed.AllLo[A]) + 1.0f;
	}
	Mesh->SetPositiveBoundsExtension(Over);
	Mesh->SetNegativeBoundsExtension(Under);
	Mesh->CalculateExtendedBounds();
	Part.Copies = AddCopies(Mesh, Of.Inks[Size], How == ShipCrew::Size::Near, ShipCrewParts::Carries);
	return Part.Copies.IsValid();
}

UInstancedStaticMeshComponent* FShipCrews::AddCopies(UStaticMesh* Mesh, UMaterialInterface* Ink, bool bShadow, int32 PerMan)
{
	AActor* Scene = Owner.Get();
	if (!Scene || !Mesh)
	{
		return nullptr;
	}
	Kept.Add(Mesh);
	UInstancedStaticMeshComponent* Copies = NewObject<UInstancedStaticMeshComponent>(Scene,
		MakeUniqueObjectName(Scene, UInstancedStaticMeshComponent::StaticClass(), FName(TEXT("ShipCrew"))));
	if (USceneComponent* On = Parent.Get())
	{
		Copies->SetupAttachment(On);
	}
	Copies->SetStaticMesh(Mesh);
	Copies->SetMaterial(0, Ink);
	Copies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copies->SetCanEverAffectNavigation(false);
	Copies->SetCastShadow(bShadow);
	if (PerMan > 0)
	{
		Copies->SetNumCustomDataFloats(PerMan);
	}
	Copies->SetRemoveSwap();
	// (each man's place a frame before, for the anti-aliasing: set before the component is registered, as its draw is made then)
	Copies->SetMobility(EComponentMobility::Movable);
	Copies->SetHasPerInstancePrevTransforms(true);
	Copies->SetVisibility(false);
	Copies->RegisterComponent();
	Kept.Add(Copies);
	return Copies;
}

bool FShipCrews::MakeOne(int32 Key)
{
	FPart& Part = Parts.FindOrAdd(Key);
	if (Part.bTried)
	{
		return false;
	}
	FBody* Of = BodyOf(Key >> 8);
	if (!Of->bDone.load(std::memory_order_acquire))
	{
		return false;
	}
	if (!Of->bTold)
	{
		Of->bTold = true;
		if (Of->bGood)
		{
			UE_LOG(LogTheater, Log, TEXT("Ships' crews: the %s sailor read and posed in %.0f ms: %d poses, %d, %d and %d points."), UTF8_TO_TCHAR(Of->File.c_str()),
				Of->Seconds * 1000.0, ShipCrew::AllPoses(), Of->Men.Of(ShipCrew::Size::Near).Points, Of->Men.Of(ShipCrew::Size::Far).Points, Of->Men.Of(ShipCrew::Size::Speck).Points);
		}
		else
		{
			UE_LOG(LogTheater, Warning, TEXT("Ships' crews: the %s sailor does not read (%s): his navy's decks are empty."), UTF8_TO_TCHAR(Of->File.c_str()), UTF8_TO_TCHAR(Of->Error.c_str()));
		}
	}
	const int32 Size = Key & 3;
	if (!Of->bGood || (Of->bTried[Size] && !Of->Inks[Size]))
	{
		Part.bTried = true;
		return false;
	}
	if (!Of->bTried[Size])
	{
		Of->bTried[Size] = true;
		MakePicture(*Of, Size);
		return true;
	}
	Part.bTried = true;
	MakePart(*Of, Key, Part);
	return true;
}

void FShipCrews::MakeSome(int32 Most, const TArray<int32>& Wanted)
{
	for (const int32 Key : Wanted)
	{
		while (Most > 0 && MakeOne(Key))
		{
			--Most;
		}
	}
	if (bAllMade || Most <= 0)
	{
		return;
	}
	// (then the rest, ahead of being asked for: the small ones first, which a ship coming nearer shows first)
	bAllMade = true;
	for (const ShipCrew::Size How : { ShipCrew::Size::Far, ShipCrew::Size::Speck, ShipCrew::Size::Near })
	{
		for (int32 Of = 0; Of < static_cast<int32>(Fleet.Kinds().size()); ++Of)
		{
			for (int32 Look = 0; Look < static_cast<int32>(Fleet.Kinds()[static_cast<size_t>(Of)].Looks.size()); ++Look)
			{
				const int32 Key = PartKey(Of, Look, static_cast<int32>(How));
				while (Most > 0 && MakeOne(Key))
				{
					--Most;
				}
				const FPart* Part = Parts.Find(Key);
				bAllMade = bAllMade && Part && Part->bTried;
				if (Most <= 0)
				{
					return;
				}
			}
		}
	}
	if (bAllMade)
	{
		UE_LOG(LogTheater, Log, TEXT("Ships' crews: %d looks at three sizes made; the poses' pictures %.1f MB on the card."), Parts.Num() / 3, PictureBytes / (1024.0 * 1024.0));
	}
}

FTransform FShipCrews::TransformOf(const ShipCrew::Stance& Man) const
{
	const FMatrix Turn = FRotationMatrix::MakeFromZX(FVector(Man.Up.X, Man.Up.Y, Man.Up.Z), FVector(Man.Ahead.X, Man.Ahead.Y, Man.Ahead.Z));
	return FTransform(Turn.ToQuat(), FVector(Man.At.X, Man.At.Y, Man.At.Z) * U, FVector(static_cast<double>(Man.Tall)));
}

void FShipCrews::Send(UInstancedStaticMeshComponent* Copies, int32 PerMan)
{
	const int32 Many = At.Num(), Had = Copies->GetInstanceCount();
	if (Many == 0 && Had == 0)
	{
		return;
	}
	if (Had > Many)
	{
		TArray<int32> Gone;
		Gone.Reserve(Had - Many);
		for (int32 Slot = Had - 1; Slot >= Many; --Slot)
		{
			Gone.Add(Slot);
		}
		Copies->RemoveInstances(Gone, true);
	}
	for (int32 Slot = Had; Slot < Many; ++Slot)
	{
		Copies->AddInstance(At[Slot], false);
	}
	if (Many > 0)
	{
		// (each man's place with the one he had a frame before, whichever of the instances he is this time)
		Copies->BatchUpdateInstancesTransforms(0, At, Before, false, false, false);
		for (int32 Slot = 0; PerMan > 0 && Slot < Many; ++Slot)
		{
			Copies->SetCustomData(Slot, TArrayView<const float>(Carried.GetData() + Slot * PerMan, PerMan), false);
		}
		// (they have gone with their ships: the box the whole of them is left out of the picture by goes too)
		static_cast<USceneComponent*>(Copies)->UpdateBounds();
	}
	if (Copies->GetVisibleFlag() != (Many > 0))
	{
		Copies->SetVisibility(Many > 0);
	}
	Copies->MarkRenderInstancesDirty();
}

void FShipCrews::DrawRods(int32 Which, const std::vector<ShipCrew::Rod>& Lines)
{
	UInstancedStaticMeshComponent* Copies = Rods[Which].Get();
	if (!Copies)
	{
		if (Lines.empty())
		{
			return;
		}
		// A round bar a metre long along x and a metre thick from its middle, shrunk and turned to each piece.
		constexpr uint32 Sides = 6;
		constexpr uint8 Paints[4][3] = { { 0x9C, 0x96, 0x84 }, { 0xA8, 0x9B, 0x78 }, { 0xD4, 0xDC, 0xDE }, { 0x7C, 0x82, 0x88 } };
		std::vector<float> Points, Facing;
		std::vector<uint8_t> Rgb;
		std::vector<uint32_t> Triangles;
		for (uint32 K = 0; K < Sides; ++K)
		{
			const float A = static_cast<float>(UE_DOUBLE_TWO_PI * K / Sides), C = FMath::Cos(A), S = FMath::Sin(A);
			Points.insert(Points.end(), { 0.0f, C, S, 1.0f, C, S });
			Facing.insert(Facing.end(), { 0.0f, C, S, 0.0f, C, S });
			for (int32 End = 0; End < 2; ++End)
			{
				Rgb.insert(Rgb.end(), { Paints[Which][0], Paints[Which][1], Paints[Which][2] });
			}
			const uint32 Next = (K + 1) % Sides;
			// (wound as the men's: their cross points out)
			Triangles.insert(Triangles.end(), { 2 * K, 2 * Next, 2 * K + 1, 2 * K + 1, 2 * Next, 2 * Next + 1 });
		}
		Copies = AddCopies(ShipCrewParts::MeshOf(Owner.Get(), Points, Facing, Rgb, Triangles, nullptr, PlainInk, U), PlainInk, false, 0);
		Rods[Which] = Copies;
		if (!Copies)
		{
			return;
		}
	}
	At.Reset();
	Before.Reset();
	auto Laid = [this](const ShipCrew::Place& From, const ShipCrew::Place& To, double Thick)
	{
		const FVector A(From.X, From.Y, From.Z), Way = FVector(To.X, To.Y, To.Z) - A;
		return FTransform(FRotationMatrix::MakeFromX(Way).ToQuat(), A * U, FVector(FMath::Max(Way.Size(), 0.001), Thick, Thick));
	};
	for (const ShipCrew::Rod& Line : Lines)
	{
		At.Add(Laid(Line.From, Line.To, Line.Thick));
		Before.Add(Laid(Line.WasFrom, Line.WasTo, Line.Thick));
	}
	Send(Copies, 0);
}

void FShipCrews::DrawPanels(bool bDark)
{
	const int32 Which = bDark ? 1 : 0;
	UInstancedStaticMeshComponent* Copies = Panels[Which].Get();
	At.Reset();
	Before.Reset();
	auto Laid = [this](const ShipCrew::Panel& Door, const ShipCrew::Place& Middle, const ShipCrew::Place& Out, const ShipCrew::Place& Up)
	{
		return FTransform(FRotationMatrix::MakeFromZX(FVector(Up.X, Up.Y, Up.Z), FVector(Out.X, Out.Y, Out.Z)).ToQuat(), FVector(Middle.X, Middle.Y, Middle.Z) * U,
			FVector(Door.Deep, Door.Wide, Door.High));
	};
	for (const ShipCrew::Panel& Door : Shown.Doors)
	{
		if (Door.bDark == bDark)
		{
			At.Add(Laid(Door, Door.At, Door.Out, Door.Up));
			Before.Add(Laid(Door, Door.WasAt, Door.WasOut, Door.WasUp));
		}
	}
	if (!Copies)
	{
		if (At.IsEmpty())
		{
			return;
		}
		// A box a metre each way about its middle, shrunk to each.
		const uint8 Grey[3] = { static_cast<uint8>(bDark ? 0x0B : 0x5D), static_cast<uint8>(bDark ? 0x0C : 0x63), static_cast<uint8>(bDark ? 0x0D : 0x67) };
		std::vector<float> Points, Facing;
		std::vector<uint8_t> Rgb;
		std::vector<uint32_t> Triangles;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			for (const float Side : { -0.5f, 0.5f })
			{
				const uint32 First = static_cast<uint32>(Points.size() / 3);
				for (int32 Corner = 0; Corner < 4; ++Corner)
				{
					float P[3] = {}, N[3] = {};
					P[Axis] = Side;
					N[Axis] = Side * 2.0f;
					P[(Axis + 1) % 3] = (Corner == 1 || Corner == 2) ? 0.5f : -0.5f;
					P[(Axis + 2) % 3] = Corner >= 2 ? 0.5f : -0.5f;
					Points.insert(Points.end(), P, P + 3);
					Facing.insert(Facing.end(), N, N + 3);
					Rgb.insert(Rgb.end(), Grey, Grey + 3);
				}
				// (their cross points out, as the rods')
				if (Side > 0.0f)
				{
					Triangles.insert(Triangles.end(), { First, First + 1, First + 2, First, First + 2, First + 3 });
				}
				else
				{
					Triangles.insert(Triangles.end(), { First, First + 2, First + 1, First, First + 3, First + 2 });
				}
			}
		}
		Copies = AddCopies(ShipCrewParts::MeshOf(Owner.Get(), Points, Facing, Rgb, Triangles, nullptr, PlainInk, U), PlainInk, false, 0);
		Panels[Which] = Copies;
		if (!Copies)
		{
			return;
		}
	}
	Send(Copies, 0);
}

void FShipCrews::Draw()
{
	if (!IsReady())
	{
		return;
	}
	Fleet.End(Shown);
	ChooseCloth(bAtOnce ? MAX_int32 : 1);
	TArray<int32> Wanted;
	const auto Want = [this, &Wanted](int32 Key)
	{
		const FPart* Part = Parts.Find(Key);
		if (!Part || !Part->bTried)
		{
			Wanted.AddUnique(Key);
		}
	};
	for (const ShipCrew::InCloth& Man : Dressed)
	{
		if (Man.bHolds)
		{
			Want(PartKey(Man.Of, HeldAlone, 0));
		}
	}
	for (const ShipCrew::Picture::Row& Row : Shown.Rows)
	{
		Want(PartKey(Row.Of, Row.Look, static_cast<int32>(Row.How)));
	}
	MakeSome(bAtOnce ? MAX_int32 : 1, Wanted);
	for (TPair<int32, FPart>& Each : Parts)
	{
		Each.Value.Now.Reset();
	}
	for (const ShipCrew::Picture::Row& Row : Shown.Rows)
	{
		// (at the size asked, or the nearest there is: every size has the same poses)
		constexpr int32 Else[3][3] = { { 0, 1, 2 }, { 1, 0, 2 }, { 2, 1, 0 } };
		for (const int32 Size : Else[static_cast<int32>(Row.How)])
		{
			FPart* Part = Parts.Find(PartKey(Row.Of, Row.Look, Size));
			if (Part && Part->Copies.IsValid())
			{
				for (const ShipCrew::Drawn& Man : Row.Men)
				{
					if (!Man.bInCloth)
					{
						Part->Now.Add(&Man);
					}
				}
				break;
			}
		}
	}
	for (const ShipCrew::InCloth& Man : Dressed)
	{
		if (FPart* Part = Man.bHolds ? Parts.Find(PartKey(Man.Of, HeldAlone, 0)) : nullptr)
		{
			Part->Now.Add(Man.Man);
		}
	}
	for (TPair<int32, FPart>& Each : Parts)
	{
		UInstancedStaticMeshComponent* Copies = Each.Value.Copies.Get();
		if (!Copies)
		{
			continue;
		}
		At.Reset();
		Before.Reset();
		Carried.Reset();
		for (const ShipCrew::Drawn* Man : Each.Value.Now)
		{
			At.Add(TransformOf(Man->Now));
			Before.Add(TransformOf(Man->Before));
			Carried.Append({ static_cast<float>(Man->Now.A), static_cast<float>(Man->Now.B), Man->Now.Share,
				static_cast<float>(Man->Before.A), static_cast<float>(Man->Before.B), Man->Before.Share, Man->Tone[0], Man->Tone[1], Man->Tone[2] });
		}
		Send(Copies, ShipCrewParts::Carries);
	}
	DrawCloth();
	DrawRods(0, Shown.Hoses);
	DrawRods(1, Shown.Ropes);
	DrawRods(2, Shown.Water);
	DrawRods(3, Shown.Ladders);
	DrawPanels(false);
	DrawPanels(true);
}

void FShipCrews::TakeSplashes(std::vector<ShipCrew::Place>& Out)
{
	Out = MoveTemp(Shown.Splashes);
	Shown.Splashes.clear();
}

void FShipCrews::Clear()
{
	Fleet.Clear();
	Wardrobe.Clear();
	Dressed.clear();
	At.Reset();
	Before.Reset();
	Carried.Reset();
	for (TPair<int32, FPart>& Each : Parts)
	{
		if (UInstancedStaticMeshComponent* Copies = Each.Value.Copies.Get())
		{
			Send(Copies, 0);
		}
	}
	for (TPair<int32, FClothPart>& Each : ClothParts)
	{
		if (UInstancedStaticMeshComponent* Copies = Each.Value.Copies.Get())
		{
			Send(Copies, 0);
		}
	}
	for (const TWeakObjectPtr<UInstancedStaticMeshComponent>& Each : Rods)
	{
		if (UInstancedStaticMeshComponent* Copies = Each.Get())
		{
			Send(Copies, 0);
		}
	}
	for (const TWeakObjectPtr<UInstancedStaticMeshComponent>& Each : Panels)
	{
		if (UInstancedStaticMeshComponent* Copies = Each.Get())
		{
			Send(Copies, 0);
		}
	}
}
