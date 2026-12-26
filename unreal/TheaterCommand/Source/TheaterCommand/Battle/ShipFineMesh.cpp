#include "Battle/ShipFineMesh.h"

#include "Async/Future.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/TheaterSpeed.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "DynamicMeshBuilder.h"
#include "LocalVertexFactory.h"
#include "MaterialShared.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveViewRelevance.h"
#include "RenderingThread.h"
#include "SceneInterface.h"
#include "SceneManagement.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "StaticMeshResources.h"
#include "TheaterCommand.h"

#include <algorithm>
#include <atomic>

/** One form of a finer ship in the picture's own buffers, kept while any ship is drawn with it. */
class FShipFineShape
{
public:
	FShipFineShape()
		: VertexFactory(GMaxRHIFeatureLevel, "FShipFineShape")
	{
	}

	FStaticMeshVertexBuffers VertexBuffers;
	FDynamicMeshIndexBuffer32 IndexBuffer;
	FLocalVertexFactory VertexFactory;
	/** Each group's run of triangles, and its box (units, in the group's own frame: a turret's house about its own
	 * pivot, its guns about theirs, or about the house's in the far form, which is drawn as one with it). */
	ShipFineCore::Mesh Ranges; // (its groups only: the points are let go once they are in the buffers)
	TArray<FBox> Boxes;
	/** Her light guns' pieces, two a mount, last among her hull's triangles, and their boxes, in her own frame (near form only). */
	std::vector<ShipFineCore::Range> Apart;
	TArray<FBox> ApartBoxes;

	/** The buffers made on the drawing thread, from what Fill put in them. Game thread, once. */
	static void Begin(const TSharedPtr<FShipFineShape, ESPMode::ThreadSafe>& Shape)
	{
		ENQUEUE_RENDER_COMMAND(ShipFineShapeBegin)([Shape](FRHICommandListImmediate& RHICmdList)
		{
			Shape->VertexBuffers.PositionVertexBuffer.InitResource(RHICmdList);
			Shape->VertexBuffers.StaticMeshVertexBuffer.InitResource(RHICmdList);
			Shape->VertexBuffers.ColorVertexBuffer.InitResource(RHICmdList);
			Shape->IndexBuffer.InitResource(RHICmdList);
			FLocalVertexFactory::FDataType Data;
			Shape->VertexBuffers.PositionVertexBuffer.BindPositionVertexBuffer(&Shape->VertexFactory, Data);
			Shape->VertexBuffers.StaticMeshVertexBuffer.BindTangentVertexBuffer(&Shape->VertexFactory, Data);
			Shape->VertexBuffers.StaticMeshVertexBuffer.BindPackedTexCoordVertexBuffer(&Shape->VertexFactory, Data);
			Shape->VertexBuffers.StaticMeshVertexBuffer.BindLightMapVertexBuffer(&Shape->VertexFactory, Data, 0);
			Shape->VertexBuffers.ColorVertexBuffer.BindColorVertexBuffer(&Shape->VertexFactory, Data);
			Shape->VertexFactory.SetData(RHICmdList, Data);
			Shape->VertexFactory.InitResource(RHICmdList);
			Shape->IndexBuffer.Indices.Empty(); // (in the picture's own memory now)
			Shape->bBegun = true;
		});
	}

	/** A new one, whose buffers are let go on the drawing thread whoever drops it last. */
	static TSharedPtr<FShipFineShape, ESPMode::ThreadSafe> Make()
	{
		return TSharedPtr<FShipFineShape, ESPMode::ThreadSafe>(new FShipFineShape(), [](FShipFineShape* Old)
		{
			if (IsInRenderingThread())
			{
				Old->End();
				delete Old;
				return;
			}
			ENQUEUE_RENDER_COMMAND(ShipFineShapeEnd)([Old](FRHICommandListImmediate&)
			{
				Old->End();
				delete Old;
			});
		});
	}

private:
	bool bBegun = false; // (drawing thread)

	void End()
	{
		if (bBegun)
		{
			VertexFactory.ReleaseResource();
			VertexBuffers.PositionVertexBuffer.ReleaseResource();
			VertexBuffers.StaticMeshVertexBuffer.ReleaseResource();
			VertexBuffers.ColorVertexBuffer.ReleaseResource();
			IndexBuffer.ReleaseResource();
			bBegun = false;
		}
	}
};

namespace ShipFineParts
{
	static FString Folder()
	{
		return FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Ships") / TEXT("Fine");
	}

	/** A mesh's packed file read and unpacked. Any thread. */
	static bool ReadMesh(const FString& Name, ShipFineCore::Form Which, ShipFineCore::Mesh& Out)
	{
		const FString Path = Folder() / FString::Printf(TEXT("%s.%s.shp"), *Name, UTF8_TO_TCHAR(ShipFineCore::NameOf(Which)));
		TArray<uint8> Packed;
		if (!FFileHelper::LoadFileToArray(Packed, *Path, FILEREAD_Silent))
		{
			return false;
		}
		uint32_t Long = 0;
		const size_t From = ShipFineCore::PackedHead(Packed.GetData(), static_cast<size_t>(Packed.Num()), Long);
		if (From == 0)
		{
			return false;
		}
		TArray<uint8> Raw;
		Raw.SetNumUninitialized(static_cast<int32>(Long));
		return FCompression::UncompressMemory(NAME_Zlib, Raw.GetData(), Raw.Num(), Packed.GetData() + From, Packed.Num() - static_cast<int32>(From))
			&& ShipFineCore::Read(Raw.GetData(), static_cast<size_t>(Raw.Num()), Out);
	}

	static FColor Stored(const ShipFineCore::Coat& Of)
	{
		FColor Out = FLinearColor(Of.Colour.R, Of.Colour.G, Of.Colour.B, Of.Colour.A).ToFColor(true);
		Out.A = Of.Finish;
		return Out;
	}

	static FVector Way(const ShipFineCore::Mesh& Of, int32 K)
	{
		const int8_t* F = &Of.Facing[static_cast<size_t>(K) * 3];
		return FVector(F[0], F[1], F[2]).GetSafeNormal(UE_DOUBLE_SMALL_NUMBER, FVector::UpVector);
	}

	static FVector At(const ShipFineCore::Mesh& Of, int32 K)
	{
		const float* P = &Of.At[static_cast<size_t>(K) * 3];
		return FVector(P[0], P[1], P[2]);
	}

	static ShipGritCore::Mark MarkOf(const ShipFineCore::Mesh& Of, const FShipFineHead& Head, int32 K, int32 Group, double PivotHigh)
	{
		const int32 Paint = Of.Paint[static_cast<size_t>(K)];
		return ShipGritCore::MarkOf(Head.Kinds.IsValidIndex(Paint) ? Head.Kinds[Paint] : ShipGritCore::Kind::None, Group, PivotHigh);
	}
}

struct FShipFineStore::FJob
{
	FString Name;
	ShipFineCore::Form Which = ShipFineCore::Form::Mid;
	double UnitsPerMetre = 100.0, Face = 0.0, Clock = 0.0;
	ShipPaintCore::Options Paint;
	ShipIce::Frost Frost;
	bool bMarks = false, bEvenShade = false;
	TSharedPtr<FShipFineHead, ESPMode::ThreadSafe> Head;
	TSharedPtr<FShipFineShape, ESPMode::ThreadSafe> Shape;
	TSharedPtr<ShipDecks::Grid, ESPMode::ThreadSafe> Decks; // (where her decks stand, if asked for: filled from the mesh)
	std::vector<std::pair<uint32_t, uint32_t>> Figures;     // (her still figures, left out where her living crew is drawn)
	uint32_t FiguresOf = 0;                                 // (the points of the near form they are of)
	TSharedPtr<ShipGunMounts::File, ESPMode::ThreadSafe> Guns; // (the pieces of her light guns and her second battery, kept apart; read by nobody else while this runs)
	double Seconds = 0.0;
	bool bGood = false;
	std::atomic<bool> bDone{ false };
	TFuture<void> Thread;

	/** Reads, paints and lays out the mesh in the buffers' own memory. Any thread; touches nothing but itself. */
	void Run()
	{
		const double Began = FPlatformTime::Seconds();
		ShipFineCore::Mesh Mesh;
		bGood = ShipFineParts::ReadMesh(Name, Which, Mesh);
		if (bGood)
		{
			if (Which == ShipFineCore::Form::Near && !Figures.empty())
			{
				if (Mesh.Points == FiguresOf)
				{
					ShipFineCore::LeaveOut(Mesh, Figures);
				}
				else
				{
					UE_LOG(LogTheater, Warning, TEXT("Stage: %s's crew file is of another near form (%u points, hers has %u): her still figures stay."), *Name, FiguresOf, Mesh.Points);
				}
			}
			if (bEvenShade && Which == ShipFineCore::Form::Near)
			{
				ShipFineCore::EvenShade(Mesh);
			}
			if (Which == ShipFineCore::Form::Near && Guns.IsValid())
			{
				if (Mesh.Points == Guns->Near)
				{
					std::vector<ShipGunMounts::Runs> Pieces;
					for (size_t K = 0; K < Guns->Many(); ++K)
					{
						Pieces.push_back(Guns->At(K).Turns);
						Pieces.push_back(Guns->At(K).Lifts);
					}
					Shape->Apart = ShipFineCore::SetApart(Mesh, Pieces);
				}
				else
				{
					UE_LOG(LogTheater, Warning, TEXT("Stage: %s's guns were measured on another near form (%u points, hers has %u): they stand as built."), *Name, Guns->Near, Mesh.Points);
				}
			}
			std::vector<ShipFineCore::Coat> Coats;
			ShipFineCore::PaintAll(Mesh, Head->Paints, Paint, Coats);
			Fill(Mesh, Coats);
			if (Decks.IsValid())
			{
				*Decks = ShipDecks::Of(Mesh.At.data(), Mesh.At.size() / 3, Mesh.Index.data(), Mesh.Index.size());
			}
		}
		Seconds = FPlatformTime::Seconds() - Began;
		bDone.store(true, std::memory_order_release);
	}

private:
	void Fill(ShipFineCore::Mesh& Mesh, const std::vector<ShipFineCore::Coat>& Coats)
	{
		const int32 Points = static_cast<int32>(Mesh.Points);
		TArray<FColor> Colours;
		Colours.SetNumUninitialized(Points);
		for (int32 K = 0; K < Points; ++K)
		{
			Colours[K] = ShipFineParts::Stored(Coats[static_cast<size_t>(K)]);
		}
		if (Frost.On())
		{
			// (S6 hook, ship ice: her points glazed as LayShip glazes an older ship's)
			FMiniatureMesh Iced;
			Iced.Vertices.SetNumUninitialized(Points);
			Iced.Normals.SetNumUninitialized(Points);
			for (int32 K = 0; K < Points; ++K)
			{
				Iced.Vertices[K] = ShipFineParts::At(Mesh, K) * UnitsPerMetre;
				Iced.Normals[K] = ShipFineParts::Way(Mesh, K);
			}
			Iced.Colors = MoveTemp(Colours);
			ShipIce::Glaze(Iced, UnitsPerMetre, Frost, Face, Clock);
			Colours = MoveTemp(Iced.Colors);
		}
		// Each group about its own pivot, so that a turret turns on its ring and its guns rise in it (the far form's guns
		// about the house's: they are drawn as one with it). Every point is one group's own.
		TArray<FVector> Pivots;
		Pivots.Init(FVector::ZeroVector, static_cast<int32>(Mesh.Groups.size()));
		for (int32 K = 0; K < Head->Turrets.Num(); ++K)
		{
			const FShipFineTurret& Turret = Head->Turrets[K];
			if (Pivots.IsValidIndex(1 + 2 * K))
			{
				Pivots[1 + 2 * K] = Turret.Pivot;
			}
			if (Pivots.IsValidIndex(2 + 2 * K))
			{
				Pivots[2 + 2 * K] = Which == ShipFineCore::Form::Far ? Turret.Pivot : Turret.GunPivot;
			}
		}
		TArray<uint8> GroupOf;
		GroupOf.SetNumZeroed(Points);
		for (size_t Group = 0; Group < Mesh.Groups.size(); ++Group)
		{
			const ShipFineCore::Range& Run = Mesh.Groups[Group];
			for (uint32 I = Run.FirstIndex; I < Run.FirstIndex + Run.Indices; ++I)
			{
				GroupOf[static_cast<int32>(Mesh.Index[I])] = static_cast<uint8>(Group);
			}
		}
		Shape->Boxes.Init(FBox(ForceInit), static_cast<int32>(Mesh.Groups.size()));
		FStaticMeshVertexBuffers& Into = Shape->VertexBuffers;
		Into.PositionVertexBuffer.Init(static_cast<uint32>(Points), false);
		Into.StaticMeshVertexBuffer.Init(static_cast<uint32>(Points), 1, false);
		Into.ColorVertexBuffer.Init(static_cast<uint32>(Points), false);
		for (int32 K = 0; K < Points; ++K)
		{
			const uint32 Slot = static_cast<uint32>(K);
			const int32 Group = GroupOf[K];
			const FVector Place = (ShipFineParts::At(Mesh, K) - Pivots[Group]) * UnitsPerMetre;
			Shape->Boxes[Group] += Place;
			const FVector3f Out(ShipFineParts::Way(Mesh, K));
			const FVector3f Along = (FMath::Abs(Out.X) < 0.98f ? FVector3f(1.0f, 0.0f, 0.0f) - Out * Out.X : FVector3f(0.0f, 1.0f, 0.0f) - Out * Out.Y).GetSafeNormal();
			Into.PositionVertexBuffer.VertexPosition(Slot) = FVector3f(Place);
			Into.StaticMeshVertexBuffer.SetVertexTangents(Slot, Along, Out ^ Along, Out);
			const ShipGritCore::Mark Mark = bMarks ? ShipFineParts::MarkOf(Mesh, *Head, K, Group, Pivots[Group].Z) : ShipGritCore::Mark();
			Into.StaticMeshVertexBuffer.SetVertexUV(Slot, 0, FVector2f(Mark.U, Mark.V));
			Into.ColorVertexBuffer.VertexColor(Slot) = Colours[K];
		}
		Shape->ApartBoxes.Init(FBox(ForceInit), static_cast<int32>(Shape->Apart.size()));
		for (int32 Piece = 0; Piece < Shape->ApartBoxes.Num(); ++Piece)
		{
			const ShipFineCore::Range& Run = Shape->Apart[static_cast<size_t>(Piece)];
			for (uint32 I = Run.FirstIndex; I < Run.FirstIndex + Run.Indices; ++I)
			{
				Shape->ApartBoxes[Piece] += ShipFineParts::At(Mesh, static_cast<int32>(Mesh.Index[I])) * UnitsPerMetre;
			}
		}
		Shape->IndexBuffer.Indices.SetNumUninitialized(static_cast<int32>(Mesh.Index.size()));
		ShipFineCore::Turned(Mesh, Shape->IndexBuffer.Indices.GetData());
		Shape->Ranges = ShipFineCore::Mesh();
		Shape->Ranges.Points = Mesh.Points;
		Shape->Ranges.Triangles = Mesh.Triangles;
		Shape->Ranges.Groups = Mesh.Groups;
		FMemory::Memcpy(Shape->Ranges.Least, Mesh.Least, sizeof(Mesh.Least));
		FMemory::Memcpy(Shape->Ranges.Most, Mesh.Most, sizeof(Mesh.Most));
	}
};

FShipFineStore::FShipFineStore(double InUnitsPerMetre, const ShipPaintCore::Options& InPaint, const ShipIce::Frost& InFrost, bool bInMarks, bool bInEvenShade)
	: UnitsPerMetre(InUnitsPerMetre)
	, Paint(InPaint)
	, Frost(InFrost)
	, bMarks(bInMarks)
	, bEvenShade(bInEvenShade)
{
	Paint.bShade = true;
}

FShipFineStore::~FShipFineStore()
{
	for (TPair<FString, FHeld>& Each : Shapes)
	{
		if (Each.Value.Making.IsValid() && Each.Value.Making->Thread.IsValid())
		{
			Each.Value.Making->Thread.Wait(); // (a mesh still being read is read to its end, and dropped)
		}
	}
}

bool FShipFineStore::Has(const FString& Name)
{
	static TMap<FString, bool> Known; // (asked once a name: the game's files do not change as it runs)
	if (const bool* Said = Known.Find(Name))
	{
		return *Said;
	}
	bool bAll = FPaths::FileExists(ShipFineParts::Folder() / (Name + TEXT(".json")));
	for (const ShipFineCore::Form Which : { ShipFineCore::Form::Near, ShipFineCore::Form::Mid, ShipFineCore::Form::Far })
	{
		bAll = bAll && FPaths::FileExists(ShipFineParts::Folder() / FString::Printf(TEXT("%s.%s.shp"), *Name, UTF8_TO_TCHAR(ShipFineCore::NameOf(Which))));
	}
	return Known.Add(Name, bAll);
}

const FShipFineHead* FShipFineStore::Head(const FString& Name)
{
	if (const TSharedPtr<FShipFineHead, ESPMode::ThreadSafe>* Known = Heads.Find(Name))
	{
		return Known->Get();
	}
	TSharedPtr<FShipFineHead, ESPMode::ThreadSafe>& Kept = Heads.Add(Name);
	FString Text;
	TSharedPtr<FJsonObject> File;
	const TArray<TSharedPtr<FJsonValue>> *Colours = nullptr, *Names = nullptr;
	if (!FFileHelper::LoadFileToString(Text, *(ShipFineParts::Folder() / (Name + TEXT(".json")))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), File)
		|| !File.IsValid() || !File->TryGetArrayField(TEXT("colours"), Colours) || !File->TryGetArrayField(TEXT("paint_names"), Names))
	{
		UE_LOG(LogTheater, Warning, TEXT("Stage: the finer ship %s does not read."), *Name);
		return nullptr;
	}
	const TSharedPtr<FShipFineHead, ESPMode::ThreadSafe> Made = MakeShared<FShipFineHead, ESPMode::ThreadSafe>();
	File->TryGetNumberField(TEXT("length"), Made->Long);
	File->TryGetNumberField(TEXT("beam"), Made->Beam);
	auto Linear = [](const FString& Hex)
	{
		const FLinearColor Colour(FColor::FromHex(Hex));
		return ShipPaintCore::Linear{ Colour.R, Colour.G, Colour.B, Colour.A };
	};
	ShipFineCore::Paints& Paints = Made->Paints;
	for (const TSharedPtr<FJsonValue>& Value : *Colours)
	{
		Paints.Colours.push_back(Linear(Value->AsString()));
	}
	std::vector<std::string> PaintNames;
	for (const TSharedPtr<FJsonValue>& Value : *Names)
	{
		PaintNames.push_back(std::string(TCHAR_TO_UTF8(*Value->AsString())));
		Made->Kinds.Add(ShipGritCore::KindOf(PaintNames.back()));
	}
	Paints.Names(PaintNames);
	if (bAir)
	{
		Paints.ForTheAir(PaintNames);
	}
	// (her rust, the dried salt and her black for soot, as the older models' reader has them: Campaign/CampaignMiniatures)
	FString Rust = TEXT("8A4E28");
	File->TryGetStringField(TEXT("rust"), Rust);
	Paints.Palette.Rust = Linear(Rust);
	const FLinearColor DriedSalt(FColor(214, 210, 198));
	Paints.Palette.Salt = { DriedSalt.R, DriedSalt.G, DriedSalt.B, DriedSalt.A };
	Paints.Palette.bSoot = Paints.Colours.size() > 8;
	if (Paints.Palette.bSoot)
	{
		Paints.Palette.Soot = Paints.Colours[8];
	}
	// (the file has x forward and y to the right: both turned, as her points are)
	auto Three = [](const TSharedPtr<FJsonObject>& Of, const TCHAR* Field, const FVector& Unsaid)
	{
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		return Of->TryGetArrayField(Field, List) && List->Num() >= 3 ? FVector(-(*List)[0]->AsNumber(), -(*List)[1]->AsNumber(), (*List)[2]->AsNumber()) : Unsaid;
	};
	auto Pair = [](const TSharedPtr<FJsonObject>& Of, const TCHAR* Field, double& OutLeast, double& OutMost)
	{
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (Of->TryGetArrayField(Field, List) && List->Num() >= 2)
		{
			OutLeast = (*List)[0]->AsNumber();
			OutMost = (*List)[1]->AsNumber();
		}
	};
	const TArray<TSharedPtr<FJsonValue>>* Turrets = nullptr;
	if (File->TryGetArrayField(TEXT("turrets"), Turrets))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Turrets)
		{
			const TSharedPtr<FJsonObject> Said = Value.IsValid() ? Value->AsObject() : nullptr;
			const TSharedPtr<FJsonObject>* Guns = nullptr;
			const TArray<TSharedPtr<FJsonValue>>* Muzzles = nullptr;
			FShipFineTurret& Turret = Made->Turrets.AddDefaulted_GetRef(); // (one that does not read still keeps its place: her groups go by it)
			if (!Said.IsValid() || !Said->TryGetObjectField(TEXT("guns"), Guns))
			{
				continue;
			}
			Said->TryGetStringField(TEXT("name"), Turret.Name);
			Said->TryGetNumberField(TEXT("rest"), Turret.Rest);
			Turret.Pivot = Three(Said, TEXT("pivot"), FVector::ZeroVector);
			Turret.TurnAxis = Three(Said, TEXT("axis"), FVector::UpVector).GetSafeNormal();
			Pair(Said, TEXT("limits"), Turret.Least, Turret.Most);
			Turret.GunPivot = Three(*Guns, TEXT("pivot"), Turret.Pivot);
			Turret.LiftAxis = Three(*Guns, TEXT("axis"), FVector::RightVector).GetSafeNormal();
			Turret.Slide = Three(*Guns, TEXT("slide"), FVector::ZeroVector).GetSafeNormal();
			Pair(*Guns, TEXT("limits"), Turret.LiftLeast, Turret.LiftMost);
			(*Guns)->TryGetNumberField(TEXT("back"), Turret.SlideMost);
			if (Said->TryGetArrayField(TEXT("muzzles"), Muzzles))
			{
				for (const TSharedPtr<FJsonValue>& One : *Muzzles)
				{
					const TArray<TSharedPtr<FJsonValue>>* Place = nullptr;
					if (One.IsValid() && One->TryGetArray(Place) && Place->Num() >= 3)
					{
						Turret.Muzzles.Add(FVector(-(*Place)[0]->AsNumber(), -(*Place)[1]->AsNumber(), (*Place)[2]->AsNumber()));
					}
				}
			}
		}
	}
	Kept = Made;
	return Kept.Get();
}

FString FShipFineStore::KeyOf(const FString& Name, ShipFineCore::Form Which, int32 Her) const
{
	return Name + TEXT(".") + UTF8_TO_TCHAR(ShipFineCore::NameOf(Which)) + (Frost.On() ? FString::Printf(TEXT("|ice%d"), Her) : FString());
}

bool FShipFineStore::InHand(const FString& Name, ShipFineCore::Form Which, int32 Her) const
{
	const FHeld* Held = Shapes.Find(KeyOf(Name, Which, Her));
	return Held && !Held->bFailed && (Held->Made.IsValid() || (Held->Making.IsValid() && Held->Making->bDone.load(std::memory_order_acquire)));
}

TSharedPtr<FShipFineShape, ESPMode::ThreadSafe> FShipFineStore::Shape(const FString& Name, ShipFineCore::Form Which, bool bNow, int32 Her, double Face, double Clock)
{
	const FString Key = KeyOf(Name, Which, Her);
	if (!Head(Name))
	{
		return nullptr;
	}
	FHeld& Held = Shapes.FindOrAdd(Key);
	Held.AskedAt = Now;
	Held.bNear = Which == ShipFineCore::Form::Near;
	if (Held.Made.IsValid() || Held.bFailed)
	{
		return Held.Made;
	}
	if (!Held.Making.IsValid())
	{
		if (!bNow)
		{
			// (one at a time: another ship's waits its turn)
			for (const TPair<FString, FHeld>& Each : Shapes)
			{
				if (Each.Value.Making.IsValid() && !Each.Value.Making->bDone.load(std::memory_order_acquire))
				{
					return nullptr;
				}
			}
		}
		const TSharedPtr<FJob, ESPMode::ThreadSafe> Job = MakeShared<FJob, ESPMode::ThreadSafe>();
		Job->Name = Name;
		Job->Which = Which;
		Job->UnitsPerMetre = UnitsPerMetre;
		Job->Face = Face;
		Job->Clock = Clock;
		Job->Paint = Paint;
		Job->Frost = Frost;
		Job->bMarks = bMarks;
		Job->bEvenShade = bEvenShade;
		Job->Head = Heads.FindRef(Name);
		if (const FLeft* Left = Which == ShipFineCore::Form::Near ? Figures.Find(Name) : nullptr)
		{
			Job->Figures = Left->Runs;
			Job->FiguresOf = Left->NearPoints;
		}
		if (Which == ShipFineCore::Form::Near)
		{
			Job->Guns = GunFiles.FindRef(Name);
		}
		Job->Shape = FShipFineShape::Make();
		if (Which == ShipFineCore::Form::Mid && !DeckGrids.Contains(Name))
		{
			Job->Decks = MakeShared<ShipDecks::Grid, ESPMode::ThreadSafe>();
		}
		Held.Making = Job;
		if (bNow)
		{
			Job->Run();
		}
		else
		{
			// (the lowest priority, as a model read ahead of the frame that wants it: FMiniatureMesh::PumpWarm)
			TWeakPtr<FJob, ESPMode::ThreadSafe> Weak = Job;
			Job->Thread = TheaterSpeed::ModelAside(FMath::Max(TheaterSpeed::QuietModel(), 3), [Weak]()
			{
				if (const TSharedPtr<FJob, ESPMode::ThreadSafe> Mine = Weak.Pin())
				{
					Mine->Run();
				}
			});
		}
	}
	if (bNow && Held.Making->Thread.IsValid())
	{
		Held.Making->Thread.Wait();
	}
	if (!Held.Making->bDone.load(std::memory_order_acquire))
	{
		return nullptr;
	}
	const TSharedPtr<FJob, ESPMode::ThreadSafe> Done = Held.Making;
	Held.Making.Reset();
	if (!Done->bGood)
	{
		Held.bFailed = true;
		UE_LOG(LogTheater, Warning, TEXT("Stage: the finer ship's mesh %s does not read."), *Key);
		return nullptr;
	}
	Held.Made = Done->Shape;
	if (Done->Decks.IsValid())
	{
		DeckGrids.Add(Name, Done->Decks);
	}
	FShipFineShape::Begin(Held.Made);
	if (Which == ShipFineCore::Form::Mid)
	{
		const ShipFineCore::Mesh& Hers = Held.Made->Ranges;
		Done->Head->Least = FVector(Hers.Least[0], Hers.Least[1], Hers.Least[2]);
		Done->Head->Most = FVector(Hers.Most[0], Hers.Most[1], Hers.Most[2]);
	}
	UE_LOG(LogTheater, Log, TEXT("Stage: finer ship %s in hand: %u points, %u triangles, %.0f ms %s."), *Key, Held.Made->Ranges.Points, Held.Made->Ranges.Triangles,
		Done->Seconds * 1000.0, bNow ? TEXT("in the frame") : TEXT("on a thread of its own"));
	return Held.Made;
}

void FShipFineStore::LeaveOut(const FString& Name, const std::vector<std::pair<uint32_t, uint32_t>>& Runs, uint32_t NearPoints)
{
	FLeft& Left = Figures.FindOrAdd(Name);
	Left.Runs = Runs;
	Left.NearPoints = NearPoints;
}

TSharedPtr<ShipGunMounts::File, ESPMode::ThreadSafe> FShipFineStore::GunsApart(const FString& Name)
{
	if (const TSharedPtr<ShipGunMounts::File, ESPMode::ThreadSafe>* Known = GunFiles.Find(Name))
	{
		return *Known;
	}
	TSharedPtr<ShipGunMounts::File, ESPMode::ThreadSafe>& Kept = GunFiles.Add(Name);
	const FString Path = FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Ships") / TEXT("Mounts") / (Name + TEXT(".json"));
	FString Text;
	if (FPaths::FileExists(Path) && FFileHelper::LoadFileToString(Text, *Path))
	{
		const TSharedPtr<ShipGunMounts::File, ESPMode::ThreadSafe> Made = MakeShared<ShipGunMounts::File, ESPMode::ThreadSafe>();
		if (!ShipGunMounts::Read(std::string(TCHAR_TO_UTF8(*Text)), *Made))
		{
			UE_LOG(LogTheater, Warning, TEXT("Stage: %s's measured guns do not read: they stand as built."), *Name);
		}
		else if (Made->Many() > 0)
		{
			Kept = Made;
		}
	}
	return Kept;
}

TSharedPtr<ShipDecks::Grid, ESPMode::ThreadSafe> FShipFineStore::Decks(const FString& Name) const
{
	return DeckGrids.FindRef(Name);
}

bool FShipFineStore::Model(const FString& Name, ShipFineCore::Form Which, FMiniatureMesh& Out, TArray<FVector2D>& OutMarks)
{
	OutMarks.Reset();
	const FShipFineHead* Hers = Head(Name);
	ShipFineCore::Mesh Mesh;
	if (!Hers || !ShipFineParts::ReadMesh(Name, Which, Mesh))
	{
		return false;
	}
	if (bEvenShade && Which == ShipFineCore::Form::Near)
	{
		ShipFineCore::EvenShade(Mesh);
	}
	std::vector<ShipFineCore::Coat> Coats;
	ShipFineCore::PaintAll(Mesh, Hers->Paints, Paint, Coats);
	const int32 Points = static_cast<int32>(Mesh.Points);
	Out.Vertices.SetNumUninitialized(Points);
	Out.Normals.SetNumUninitialized(Points);
	Out.Colors.SetNumUninitialized(Points);
	for (int32 K = 0; K < Points; ++K)
	{
		Out.Vertices[K] = ShipFineParts::At(Mesh, K) * UnitsPerMetre;
		Out.Normals[K] = ShipFineParts::Way(Mesh, K);
		Out.Colors[K] = ShipFineParts::Stored(Coats[static_cast<size_t>(K)]);
	}
	if (bMarks)
	{
		// (her guns lie stowed in it and are no pieces of their own any more: every place is told from her waterline)
		OutMarks.Reserve(Points);
		for (int32 K = 0; K < Points; ++K)
		{
			const ShipGritCore::Mark Mark = ShipFineParts::MarkOf(Mesh, *Hers, K, 0, 0.0);
			OutMarks.Emplace(Mark.U, Mark.V);
		}
	}
	Out.Triangles.SetNumUninitialized(static_cast<int32>(Mesh.Index.size()));
	ShipFineCore::Turned(Mesh, Out.Triangles.GetData());
	return true;
}

void FShipFineStore::Tidy(double InNow)
{
	Now = InNow;
	for (auto It = Shapes.CreateIterator(); It; ++It)
	{
		const FHeld& Held = It.Value();
		if (Held.bNear && Held.Made.IsValid() && (Now - Held.AskedAt > 20.0 || Now < Held.AskedAt - 1.0))
		{
			It.RemoveCurrent();
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------

namespace
{
	/** Runs of a shared mesh, most often one, drawn once and kept (Campaign/TheaterStillMesh's own way, off shared buffers). */
	class FShipFineProxy final : public FPrimitiveSceneProxy
	{
	public:
		virtual SIZE_T GetTypeHash() const override
		{
			static size_t UniquePointer;
			return reinterpret_cast<size_t>(&UniquePointer);
		}

		FShipFineProxy(UShipFineComponent* Component, const TSharedPtr<FShipFineShape, ESPMode::ThreadSafe>& InShape, std::vector<ShipFineCore::Range>&& InRuns)
			: FPrimitiveSceneProxy(Component)
			, Shape(InShape)
			, Runs(MoveTemp(InRuns))
			, Material(Component->GetMaterial(0))
			, MaterialRelevance(Component->GetMaterialRelevance(GetScene().GetShaderPlatform()))
		{
			// (a move only updates this proxy's own uniform buffer, and the kept orders stand)
			bStaticElementsAlwaysUseProxyPrimitiveUniformBuffer = true;
			if (!Material)
			{
				Material = UMaterial::GetDefaultMaterial(MD_Surface);
			}
		}

		virtual void DrawStaticElements(FStaticPrimitiveDrawInterface* PDI) override
		{
			PDI->ReserveMemoryForMeshes(static_cast<int32>(Runs.size()));
			for (const ShipFineCore::Range& Run : Runs)
			{
				FMeshBatch Mesh;
				FMeshBatchElement& Element = Mesh.Elements[0];
				Element.IndexBuffer = &Shape->IndexBuffer;
				Element.FirstIndex = Run.FirstIndex;
				Element.NumPrimitives = Run.Indices / 3;
				Element.MinVertexIndex = Run.LeastPoint;
				Element.MaxVertexIndex = Run.MostPoint;
				Mesh.VertexFactory = &Shape->VertexFactory;
				Mesh.MaterialRenderProxy = Material->GetRenderProxy();
				Mesh.ReverseCulling = IsLocalToWorldDeterminantNegative();
				Mesh.Type = PT_TriangleList;
				Mesh.DepthPriorityGroup = SDPG_World;
				Mesh.bCanApplyViewModeOverrides = false;
				Mesh.LODIndex = 0;
				PDI->DrawMesh(Mesh, FLT_MAX);
			}
		}

		virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
		{
			FPrimitiveViewRelevance Result;
			Result.bDrawRelevance = IsShown(View);
			Result.bShadowRelevance = IsShadowCast(View);
			Result.bStaticRelevance = true;
			Result.bDynamicRelevance = false;
			Result.bRenderInMainPass = ShouldRenderInMainPass();
			Result.bUsesLightingChannels = GetLightingChannelMask() != GetDefaultLightingChannelMask();
			Result.bRenderCustomDepth = ShouldRenderCustomDepth();
			Result.bTranslucentSelfShadow = bCastVolumetricTranslucentShadow;
			MaterialRelevance.SetPrimitiveViewRelevance(Result);
			Result.bVelocityRelevance = DrawsVelocity() && Result.bOpaque && Result.bRenderInMainPass;
			return Result;
		}

		virtual bool CanBeOccluded() const override
		{
			return !MaterialRelevance.bDisableDepthTest;
		}

		virtual uint32 GetMemoryFootprint() const override
		{
			return static_cast<uint32>(sizeof(*this) + GetAllocatedSize());
		}

	private:
		TSharedPtr<FShipFineShape, ESPMode::ThreadSafe> Shape;
		std::vector<ShipFineCore::Range> Runs;
		UMaterialInterface* Material = nullptr;
		FMaterialRelevance MaterialRelevance;
	};
}

UShipFineComponent::UShipFineComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetGenerateOverlapEvents(false);
}

void UShipFineComponent::Draw(const TSharedPtr<FShipFineShape, ESPMode::ThreadSafe>& Given, int32 First, int32 Last)
{
	if (Drawn == Given && FirstGroup == First && LastGroup == Last && OnlyPiece < 0)
	{
		return;
	}
	Drawn = Given;
	FirstGroup = First;
	LastGroup = Last;
	OnlyPiece = -1;
	LeftPieces.Reset();
	UpdateBounds();
	MarkRenderStateDirty();
}

void UShipFineComponent::DrawApart(const TSharedPtr<FShipFineShape, ESPMode::ThreadSafe>& Given, int32 Piece)
{
	if (Drawn == Given && OnlyPiece == Piece)
	{
		return;
	}
	Drawn = Given;
	FirstGroup = LastGroup = 0;
	OnlyPiece = Piece;
	LeftPieces.Reset();
	UpdateBounds();
	MarkRenderStateDirty();
}

void UShipFineComponent::LeavePieces(const TArray<int32>& Pieces)
{
	TArray<int32> Sorted = Pieces;
	Sorted.Sort();
	if (Sorted != LeftPieces)
	{
		LeftPieces = MoveTemp(Sorted);
		MarkRenderStateDirty(); // (her bounds stay the whole ship's)
	}
}

int32 UShipFineComponent::PiecesOf(const TSharedPtr<FShipFineShape, ESPMode::ThreadSafe>& Of)
{
	return Of.IsValid() ? static_cast<int32>(Of->Apart.size()) : 0;
}

void UShipFineComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	Super::OnComponentDestroyed(bDestroyingHierarchy);
	Drawn.Reset();
}

void UShipFineComponent::BeginDestroy()
{
	Super::BeginDestroy();
	Drawn.Reset(); // (while the drawing thread is still there to let its buffers go)
}

FPrimitiveSceneProxy* UShipFineComponent::CreateSceneProxy()
{
	if (!Drawn.IsValid())
	{
		return nullptr;
	}
	std::vector<ShipFineCore::Range> Runs;
	if (OnlyPiece >= 0)
	{
		Runs.push_back(static_cast<size_t>(OnlyPiece) < Drawn->Apart.size() ? Drawn->Apart[static_cast<size_t>(OnlyPiece)] : ShipFineCore::Range());
	}
	else
	{
		Runs = ShipFineCore::Without(Drawn->Ranges.Between(FirstGroup, LastGroup), Drawn->Apart, std::vector<int>(LeftPieces.GetData(), LeftPieces.GetData() + LeftPieces.Num()));
	}
	Runs.erase(std::remove_if(Runs.begin(), Runs.end(), [](const ShipFineCore::Range& Of) { return Of.Indices == 0; }), Runs.end());
	return Runs.empty() ? nullptr : new FShipFineProxy(this, Drawn, MoveTemp(Runs));
}

FBoxSphereBounds UShipFineComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	FBox Box(ForceInit);
	if (Drawn.IsValid() && OnlyPiece >= 0)
	{
		if (Drawn->ApartBoxes.IsValidIndex(OnlyPiece))
		{
			Box += Drawn->ApartBoxes[OnlyPiece];
		}
	}
	else if (Drawn.IsValid())
	{
		for (int32 K = FirstGroup; K <= LastGroup; ++K)
		{
			if (Drawn->Boxes.IsValidIndex(K))
			{
				Box += Drawn->Boxes[K];
			}
		}
	}
	return Box.IsValid ? FBoxSphereBounds(Box).TransformBy(LocalToWorld) : FBoxSphereBounds(LocalToWorld.GetLocation(), FVector::ZeroVector, 0.0);
}
