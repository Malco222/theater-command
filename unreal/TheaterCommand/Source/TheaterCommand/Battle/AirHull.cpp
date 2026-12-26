#include "Battle/AirHull.h"

#include "Async/Async.h" // (AsyncThread: TearAside; Async: CutAside)
#include "Async/ParallelFor.h"
#include "Battle/AirBands.h"
#include "Battle/StraightMesh.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	using AirHullPack::Glass;
	using AirHullPack::Kinds;
	using AirHullPack::Levels;
	using AirHullPack::V3;

	// (Speed, 26 December 2026.) An air battle's opening is held behind its black for as long as its aircraft take to make:
	// 5.7 s over Bremen on the MacBook Air (24 December), a second of it the new B-17's 19 meshes alone.
	TAutoConsoleVariable<int32> CVarQuickPlanes(
		TEXT("tc.Speed.QuickPlanes"), 0,
		TEXT("(for measuring first) 1 hands an air battle's aircraft (the painted ones close to, what is laid over them, their torn parts and soot, and every aircraft's copies far off) straight to the buffers Unreal draws from, filled on the threads that lay them, and works a painted type's near shape out once for all the shares of the dirt it flies in; 0 takes them through Unreal's slow editing format first and works that shape out again for every share, as before. Read as each is made. The same picture either way."));

	/** A mesh's slots by their names: her parts', and those of one past 300 m (AirFar::Part). */
	constexpr int32 MostSlots = 4;
	static_assert(Kinds <= MostSlots && AirFar::Parts <= MostSlots, "a slot a kind");
	const TCHAR* const HullSlots[Kinds] = { TEXT("SheetA"), TEXT("SheetB"), TEXT("Glass") };
	const TCHAR* const FarSlots[AirFar::Parts] = { TEXT("SheetA"), TEXT("SheetB"), TEXT("InkA"), TEXT("InkB") };

	/** A mesh's one level as it is filled: a section a kind of her skin, made as the first triangle of it comes. Filled into
	 * the engine's editing format, D, or (bStraight: tc.Speed.QuickPlanes) as the drawing buffers take it: the same points in
	 * the same order, and each kind's triangles by themselves until it is whole (Straighten). */
	struct FHullLevel
	{
		FMeshDescription D;
		FPolygonGroupID Section[MostSlots];
		bool bSection[MostSlots] = {};
		const TCHAR* const* Slots = HullSlots;
		int32 Triangles = 0;
		bool bStraight = false;
		StraightMesh::FLevel Whole;
		TArray<uint32> LaidOf[MostSlots];
		TArray<int32> LaidFirst; // (the kinds, in the order they came: the sections' own)

		FHullLevel(const TCHAR* const* InSlots = HullSlots, bool bInStraight = false) : Slots(InSlots), bStraight(bInStraight)
		{
			if (bStraight)
			{
				return;
			}
			FStaticMeshAttributes Attributes(D);
			Attributes.Register();
			Attributes.GetVertexInstanceUVs().SetNumChannels(1);
		}

		/** A point as it is handed over. */
		struct FPoint
		{
			FVector3f At = FVector3f::ZeroVector, Out = FVector3f::UpVector, Along = FVector3f::ForwardVector;
			float Side = 1.0f;
			FVector2f Uv = FVector2f::ZeroVector;
			FColor Colour = FColor::White;
		};
		static_assert(sizeof(FPoint) == 52, "nothing between or inside that nobody wrote (AirHullPack::Alike)");

		/** Points of one kind and their triangles. Fill gives point I its place, facing, sheet way and side, sheet place
		 * and colour. Her file's corners run the other way round to the engine's, so each triangle's last two change
		 * places. bOnce: points that are the same to the last bit are laid once and shared (what is cut from her has three of
		 * its own a triangle): the same triangles in the same order, a third of the points or fewer. */
		template <typename TFill>
		void Add(int32 Kind, int32 Count, const std::vector<uint32_t>& Corners, const TFill& Fill, bool bOnce = false)
		{
			if (Count <= 0 || Corners.size() < 3)
			{
				return;
			}
			if (bStraight)
			{
				AddStraight(Kind, Count, Corners, Fill, bOnce);
				return;
			}
			FStaticMeshAttributes Attributes(D);
			auto Positions = Attributes.GetVertexPositions();
			auto Normals = Attributes.GetVertexInstanceNormals();
			auto Tangents = Attributes.GetVertexInstanceTangents();
			auto Signs = Attributes.GetVertexInstanceBinormalSigns();
			auto Colours = Attributes.GetVertexInstanceColors();
			auto Uvs = Attributes.GetVertexInstanceUVs();
			if (!bSection[Kind])
			{
				bSection[Kind] = true;
				Section[Kind] = D.CreatePolygonGroup();
				Attributes.GetPolygonGroupMaterialSlotNames()[Section[Kind]] = FName(Slots[Kind]);
			}
			// (bOnce: all of them first, and each one's number or that of the first like it)
			TArray<FPoint> Points;
			std::vector<uint32_t> First;
			int32 Unlike = Count;
			if (bOnce)
			{
				Points.SetNum(Count);
				for (int32 I = 0; I < Count; ++I)
				{
					FPoint& P = Points[I];
					Fill(I, P.At, P.Out, P.Along, P.Side, P.Uv, P.Colour);
				}
				First = AirHullPack::Alike(Points.GetData(), static_cast<size_t>(Count), sizeof(FPoint));
				for (size_t I = 0; I < First.size(); ++I)
				{
					Unlike -= First[I] != I ? 1 : 0;
				}
			}
			D.ReserveNewVertices(Unlike);
			D.ReserveNewVertexInstances(Unlike);
			D.ReserveNewTriangles(static_cast<int32>(Corners.size() / 3));
			TArray<FVertexInstanceID> Laid;
			Laid.SetNum(Count);
			for (int32 I = 0; I < Count; ++I)
			{
				FPoint P;
				if (!bOnce)
				{
					Fill(I, P.At, P.Out, P.Along, P.Side, P.Uv, P.Colour);
				}
				else if (const int32 Its = static_cast<int32>(First[static_cast<size_t>(I)]); Its != I)
				{
					Laid[I] = Laid[Its]; // (the first of them always comes before)
					continue;
				}
				else
				{
					P = Points[I];
				}
				const FVertexID Vertex = D.CreateVertex();
				Positions[Vertex] = P.At;
				const FVertexInstanceID Corner = D.CreateVertexInstance(Vertex);
				Normals[Corner] = P.Out.GetSafeNormal(1e-6f, FVector3f::UpVector);
				Tangents[Corner] = P.Along.GetSafeNormal(1e-6f, FVector3f::ForwardVector);
				Signs[Corner] = P.Side < 0.0f ? -1.0f : 1.0f;
				Colours[Corner] = FVector4f(FLinearColor(P.Colour));
				Uvs.Set(Corner, 0, P.Uv);
				Laid[I] = Corner;
			}
			for (size_t T = 0; T + 2 < Corners.size(); T += 3)
			{
				const int32 A = static_cast<int32>(Corners[T]), B = static_cast<int32>(Corners[T + 1]), C = static_cast<int32>(Corners[T + 2]);
				if (A == B || B == C || C == A || !Laid.IsValidIndex(A) || !Laid.IsValidIndex(B) || !Laid.IsValidIndex(C))
				{
					continue;
				}
				if (bOnce && (First[Corners[T]] == First[Corners[T + 1]] || First[Corners[T + 1]] == First[Corners[T + 2]] || First[Corners[T + 2]] == First[Corners[T]]))
				{
					continue; // (two corners in one place: nothing of it was ever drawn)
				}
				const FVertexInstanceID Three[3] = { Laid[A], Laid[C], Laid[B] };
				D.CreateTriangle(Section[Kind], TArrayView<const FVertexInstanceID>(Three, 3));
				++Triangles;
			}
		}

		/** (tc.Speed.QuickPlanes) Add's, for the drawing buffers: every point and triangle it lays, numbered as it numbers them. */
		template <typename TFill>
		void AddStraight(int32 Kind, int32 Count, const std::vector<uint32_t>& Corners, const TFill& Fill, bool bOnce)
		{
			if (!bSection[Kind])
			{
				bSection[Kind] = true;
				LaidFirst.Add(Kind);
			}
			const auto Lay = [](StraightMesh::FPoint& To, const FPoint& P)
			{
				To.At = P.At;
				To.Normal = P.Out.GetSafeNormal(1e-6f, FVector3f::UpVector);
				To.Along = P.Along.GetSafeNormal(1e-6f, FVector3f::ForwardVector);
				To.Side = P.Side < 0.0f ? -1.0f : 1.0f;
				To.Uv = P.Uv;
				To.Colour = P.Colour;
			};
			// (each point's number: its place in what is given, or bOnce that of the first like it)
			const uint32 Before = static_cast<uint32>(Whole.Points.Num());
			std::vector<uint32_t> First;
			std::vector<uint32> Number;
			if (bOnce)
			{
				TArray<FPoint> Points;
				Points.SetNum(Count);
				for (int32 I = 0; I < Count; ++I)
				{
					FPoint& P = Points[I];
					Fill(I, P.At, P.Out, P.Along, P.Side, P.Uv, P.Colour);
				}
				First = AirHullPack::Alike(Points.GetData(), static_cast<size_t>(Count), sizeof(FPoint));
				Number.resize(static_cast<size_t>(Count));
				uint32 Next = Before;
				for (size_t I = 0; I < Number.size(); ++I)
				{
					Number[I] = First[I] == I ? Next++ : Number[First[I]]; // (the first of them always comes before)
				}
				Whole.Points.SetNum(static_cast<int32>(Next));
				for (size_t I = 0; I < Number.size(); ++I)
				{
					if (First[I] == I)
					{
						Lay(Whole.Points[static_cast<int32>(Number[I])], Points[static_cast<int32>(I)]);
					}
				}
			}
			else
			{
				Whole.Points.SetNum(static_cast<int32>(Before) + Count);
				for (int32 I = 0; I < Count; ++I)
				{
					FPoint P;
					Fill(I, P.At, P.Out, P.Along, P.Side, P.Uv, P.Colour);
					Lay(Whole.Points[static_cast<int32>(Before) + I], P);
				}
			}
			TArray<uint32>& Into = LaidOf[Kind];
			Into.Reserve(Into.Num() + static_cast<int32>(Corners.size()));
			const size_t Most = static_cast<size_t>(Count);
			for (size_t T = 0; T + 2 < Corners.size(); T += 3)
			{
				const size_t A = Corners[T], B = Corners[T + 1], C = Corners[T + 2];
				if (A == B || B == C || C == A || A >= Most || B >= Most || C >= Most || (bOnce && (First[A] == First[B] || First[B] == First[C] || First[C] == First[A])))
				{
					continue;
				}
				for (const size_t Corner : { A, C, B })
				{
					Into.Add(bOnce ? Number[Corner] : Before + static_cast<uint32>(Corner));
				}
				++Triangles;
			}
		}

		/** (tc.Speed.QuickPlanes) What was laid, whole: a section a kind, one after the other. It is taken from here. */
		StraightMesh::FLevel Straighten()
		{
			Whole.Corners.Reserve(Triangles * 3);
			for (const int32 Kind : LaidFirst)
			{
				Whole.Begin(Kind);
				Whole.Corners.Append(LaidOf[Kind]);
				LaidOf[Kind].Empty();
			}
			// (a sheet is 4,096 across: HullMesh says why)
			Whole.bFine = true;
			return MoveTemp(Whole);
		}
	};

	/** So many levels to be filled, all in the one form (tc.Speed.QuickPlanes, asked once a mesh). */
	TArray<FHullLevel> LevelsOf(int32 Count, const TCHAR* const* Slots = HullSlots)
	{
		const bool bStraight = AirHull::Straight();
		TArray<FHullLevel> Out;
		Out.Reserve(Count);
		for (int32 L = 0; L < Count; ++L)
		{
			Out.Emplace(Slots, bStraight);
		}
		return Out;
	}

	/** (tc.Speed.QuickPlanes) These levels' drawing buffers, filled on the thread that laid them. None where they are in the
	 * editing format, or one of them has nothing in it: HullMesh makes no mesh of those. */
	StraightMesh::FFilled BuffersOf(TArrayView<FHullLevel> From)
	{
		for (const FHullLevel& Level : From)
		{
			if (!Level.bStraight || Level.Triangles == 0)
			{
				return StraightMesh::FFilled();
			}
		}
		TArray<StraightMesh::FLevel> Whole;
		Whole.Reserve(From.Num());
		for (FHullLevel& Level : From)
		{
			Whole.Add(Level.Straighten());
		}
		return StraightMesh::Prepare(Whole, false);
	}

	/** The levels as one mesh on her inks, Buffers theirs where they were laid straight (BuffersOf: taken from there). Over
	 * makes its measure: the box it is to have, or none for its own and a little more. */
	UStaticMesh* HullMesh(UObject* Owner, const TCHAR* Name, const TArray<FHullLevel>& From, StraightMesh::FFilled& Buffers, const TArray<UMaterialInterface*>& Inks, double U, const FBox& Over)
	{
		TArray<const FMeshDescription*> Descriptions;
		for (const FHullLevel& Level : From)
		{
			// (a level with nothing in it is no level: the engine would draw nothing from there on)
			if (Level.Triangles > 0)
			{
				Descriptions.Add(&Level.D);
			}
		}
		if (!Owner || Descriptions.Num() == 0 || Descriptions.Num() != From.Num())
		{
			return nullptr;
		}
		UStaticMesh* Made = NewObject<UStaticMesh>(Owner, MakeUniqueObjectName(Owner, UStaticMesh::StaticClass(), FName(Name)));
		for (int32 K = 0; K < Inks.Num() && K < MostSlots; ++K)
		{
			Made->GetStaticMaterials().Add(FStaticMaterial(Inks[K], FName(From[0].Slots[K])));
		}
		// (a sheet is 4,096 across, and half a number is not fine enough to say where on it: whole ones, and whole tangents)
		if (From[0].bStraight)
		{
			if (!StraightMesh::Finish(*Made, MoveTemp(Buffers)))
			{
				return nullptr;
			}
		}
		else
		{
			TArray<UStaticMesh::FBuildMeshDescriptionsLODParams> Fine;
			for (int32 L = 0; L < Descriptions.Num(); ++L)
			{
				UStaticMesh::FBuildMeshDescriptionsLODParams& Each = Fine.AddDefaulted_GetRef();
				Each.bUseFullPrecisionUVs = true;
				Each.bUseHighPrecisionTangentBasis = true;
			}
			UStaticMesh::FBuildMeshDescriptionsParams Params;
			Params.bMarkPackageDirty = false;
			Params.bBuildSimpleCollision = false;
			Params.bCommitMeshDescription = false;
			Params.bFastBuild = true;
			Params.PerLODOverrides = Fine;
			Made->BuildFromMeshDescriptions(Descriptions, Params);
		}
		FStaticMeshRenderData* Drawn = Made->GetRenderData();
		if (!Drawn || Drawn->LODResources.Num() == 0)
		{
			return nullptr;
		}
		const FBox Own = Made->GetBounds().GetBox();
		const double Least = 0.01 * U;
		const FVector More = Over.IsValid ? Over.Max - Own.Max : FVector(6.0 * Least), Less = Over.IsValid ? Own.Min - Over.Min : FVector(6.0 * Least);
		Made->SetPositiveBoundsExtension(FVector(FMath::Max(More.X, Least), FMath::Max(More.Y, Least), FMath::Max(More.Z, Least)));
		Made->SetNegativeBoundsExtension(FVector(FMath::Max(Less.X, Least), FMath::Max(Less.Y, Least), FMath::Max(Less.Z, Least)));
		Made->CalculateExtendedBounds();
		// (each further level from its distance, by the share of the screen her measure fills there at the usual lens)
		const double Reach = FMath::Max(1.0, static_cast<double>(Made->GetBounds().SphereRadius)) / FMath::Tan(FMath::DegreesToRadians(25.0));
		float Last = 1e9f;
		for (int32 L = 1; L < Drawn->LODResources.Num() && L < Levels && L < MAX_STATIC_MESH_LODS; ++L)
		{
			const float Share = FMath::Min(static_cast<float>(Reach / (AirHull::LevelFromM[L] * U)), Last * 0.95f);
			Drawn->ScreenSize[L].Default = Share;
			Last = Share;
		}
		return Made;
	}
}

namespace AirHull
{
	bool Straight()
	{
		return CVarQuickPlanes.GetValueOnAnyThread() != 0;
	}

	struct FInkFilled
	{
		TArray<FHullLevel> Of;
		StraightMesh::FFilled Buffers; // (tc.Speed.QuickPlanes: all of them as the drawing takes them)
		double U = 100.0;
	};

	struct FFarFilled
	{
		TArray<FHullLevel> Of; // a mesh of its own each
		TArray<StraightMesh::FFilled> Buffers;
		double U = 100.0;
	};

	namespace
	{
		/** One corner of paint in her file's own frame. */
		AirHullPack::Painted PaintedOf(const FPaint& Paint, int32 I, const FFrame& Frame)
		{
			AirHullPack::Painted Each;
			Each.At = Frame.PlaceBack(Paint.Points[I]);
			Each.Out = Frame.WayBack(Paint.Facings[I]);
			Each.Rgb[0] = Paint.Colours[I].R;
			Each.Rgb[1] = Paint.Colours[I].G;
			Each.Rgb[2] = Paint.Colours[I].B;
			return Each;
		}
		std::vector<AirHullPack::Painted> PaintedOf(const FPaint& Paint, const FFrame& Frame)
		{
			std::vector<AirHullPack::Painted> Corners;
			Corners.reserve(static_cast<size_t>(Paint.Points.Num()));
			for (int32 I = 0; I < Paint.Points.Num(); ++I)
			{
				Corners.push_back(PaintedOf(Paint, I, Frame));
			}
			return Corners;
		}

		/** Content/Models/Hull/<Kind>.hull read, and her skin sorted; null, and why, where it cannot be. */
		FPackRef ReadHull(const FString& Kind, FString& Why)
		{
			const FString File = FString::Printf(TEXT("Hull/%s.hull"), *Kind);
			TArray<uint8> Bytes;
			if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("Models") / File), FILEREAD_Silent))
			{
				Why = FString::Printf(TEXT("Content/Models/%s is not in the build"), *File);
				return nullptr;
			}
			TSharedPtr<FPack, ESPMode::ThreadSafe> Fresh = MakeShared<FPack, ESPMode::ThreadSafe>();
			std::string Said;
			if (!AirHullPack::Read(Bytes.GetData(), static_cast<size_t>(Bytes.Num()), Fresh->Hull, Said))
			{
				Why = FString::Printf(TEXT("Content/Models/%s could not be read: %s"), *File, UTF8_TO_TCHAR(Said.c_str()));
				return nullptr;
			}
			Fresh->Skin.Make(Fresh->Hull);
			return Fresh;
		}
	}

	FPackRef Read(FString& Why)
	{
		static FPackRef Kept;
		static FString Refused;
		static bool bRead = false;
		if (!bRead)
		{
			bRead = true;
			Kept = ReadHull(TEXT("B17New"), Refused);
		}
		Why = Refused;
		return Kept;
	}

	FPackRef ReadKind(const FString& Kind, FString& Why)
	{
		static TMap<FString, TWeakPtr<const FPack, ESPMode::ThreadSafe>> Lent;
		if (const TWeakPtr<const FPack, ESPMode::ThreadSafe>* Had = Lent.Find(Kind))
		{
			if (const FPackRef Still = Had->Pin(); Still.IsValid())
			{
				return Still;
			}
		}
		const FPackRef Fresh = ReadHull(Kind, Why);
		Lent.Add(Kind, TWeakPtr<const FPack, ESPMode::ThreadSafe>(Fresh));
		return Fresh;
	}

	TSharedPtr<FInkFilled, ESPMode::ThreadSafe> FillOf(const TArray<const AirHullPack::Group*>& Groups, const FFrame& Frame, double Half, bool bCut, bool bAlone)
	{
		TSharedPtr<FInkFilled, ESPMode::ThreadSafe> Made = MakeShared<FInkFilled, ESPMode::ThreadSafe>();
		Made->U = Frame.U;
		TArray<FHullLevel>& Filled = Made->Of;
		Filled = LevelsOf(Levels);
		ParallelFor(Levels, [&Filled, &Groups, &Frame, Half, bCut](int32 L)
		{
			for (const AirHullPack::Group* Group : Groups)
			{
				for (int32 Kind = 0; Kind < Kinds; ++Kind)
				{
					const AirHullPack::Piece& From = Group->Of[L][Kind];
					Filled[L].Add(Kind, static_cast<int32>(From.Points()), From.Corners, [&From, &Frame, Kind, Half](int32 I, FVector3f& At, FVector3f& Out, FVector3f& Along, float& Side, FVector2f& Uv, FColor& Colour)
					{
						const size_t K = static_cast<size_t>(I);
						At = FVector3f(Frame.Place({ From.At[K * 3], From.At[K * 3 + 1], From.At[K * 3 + 2] }));
						Out = FVector3f(Frame.Way({ From.Out[K * 4] / 32767.0, From.Out[K * 4 + 1] / 32767.0, From.Out[K * 4 + 2] / 32767.0 }));
						Along = FVector3f(Frame.Way({ From.Along[K * 4] / 32767.0, From.Along[K * 4 + 1] / 32767.0, From.Along[K * 4 + 2] / 32767.0 }));
						Side = From.Along[K * 4 + 3] < 0 ? -1.0f : 1.0f;
						Uv = FVector2f(From.Uv[K * 2], From.Uv[K * 2 + 1]);
						// (on her painted sheets the alpha is her place across, for M_AirHull's sway; on her glass, its own)
						Colour = FColor(From.Colour[K * 4], From.Colour[K * 4 + 1], From.Colour[K * 4 + 2], Kind < 2 ? AirHullOwn::Across(From.At[K * 3], From.At[K * 3 + 1], Half) : From.Colour[K * 4 + 3]);
					}, bCut);
				}
			}
		}, bAlone ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None);
		Made->Buffers = BuffersOf(Filled);
		return Made;
	}

	UStaticMesh* FilledMeshOf(UObject* Owner, FInkFilled& Filled, const TArray<UMaterialInterface*>& Inks, const UStaticMesh* Body)
	{
		return HullMesh(Owner, TEXT("AirHullMesh"), Filled.Of, Filled.Buffers, Inks, Filled.U, Body ? Body->GetBounds().GetBox() : FBox(ForceInit));
	}

	UStaticMesh* MeshOf(UObject* Owner, const TArray<const AirHullPack::Group*>& Groups, const FFrame& Frame, const TArray<UMaterialInterface*>& Inks, const UStaticMesh* Body, double Half)
	{
		return FilledMeshOf(Owner, *FillOf(Groups, Frame, Half), Inks, Body);
	}

	namespace
	{
		/** The paint laid, cut as she tears: a wreck's parts take their own. */
		void CutInk(FLaying& Laying)
		{
			Laying.Cut = MakeUnique<AirHullPack::Ink[]>(AirHullTear::Parts);
			Laying.CutFar = MakeUnique<AirHullPack::Ink[]>(AirHullTear::Parts);
			AirHullTear::TearInk(Laying.Ink, Laying.Cut.Get());
			AirHullTear::TearInk(Laying.Far, Laying.CutFar.Get());
		}
	}

	TSharedPtr<FLaying, ESPMode::ThreadSafe> Lay(const FPackRef& Pack, const FFrame& Frame, FPaint&& Earned, FPaint&& Marks, bool bCut, int32 Over)
	{
		TSharedPtr<FLaying, ESPMode::ThreadSafe> Laying = MakeShared<FLaying, ESPMode::ThreadSafe>();
		// (the thread holds what it reads and what it fills: a battle that ends before it is done leaves it to finish)
		Laying->Done = AirBands::Aside([Filled = Laying, From = Pack, Where = Frame, Coat = MoveTemp(Earned), Stars = MoveTemp(Marks), bCut, Over]()
		{
			const double Began = FPlatformTime::Seconds();
			std::vector<AirHullPack::Painted> Corners = PaintedOf(Stars, Where);
			AirHullPack::WaysOf(Corners);
			// (over a group's colours: a tail in them carries her number)
			const int32 Under = Over + (Coat.Points.Num() > 0 ? 1 : 0);
			const std::vector<uint8_t> Coats = AirHullPack::CoatsUnder(Corners);
			const auto LayAll = [&](AirHullPack::Layer&& Brush)
			{
				for (int32 T = 0; T + 2 < Coat.Points.Num(); T += 3)
				{
					Brush.Lay(PaintedOf(Coat, T, Where), PaintedOf(Coat, T + 1, Where), PaintedOf(Coat, T + 2, Where));
				}
				for (size_t T = 0; T < Coats.size(); ++T)
				{
					Brush.LayMark(Corners[T * 3], Corners[T * 3 + 1], Corners[T * 3 + 2], Under + Coats[T]);
				}
			};
			LayAll(AirHullPack::Layer(From->Hull, From->Skin, Filled->Ink));
			LayAll(AirHullPack::Layer(From->Hull, From->Skin, Filled->Far, AirHullPack::FarInkBend, AirHullPack::FarInkEdge));
			Filled->Filled = FillInk(Filled->Ink, Filled->Far, FFrame{ FVector::ZeroVector, Where.U });
			if (bCut)
			{
				CutInk(*Filled);
			}
			Filled->Ms = 1000.0 * (FPlatformTime::Seconds() - Began);
		});
		return Laying;
	}

	TSharedPtr<FLaying, ESPMode::ThreadSafe> LayOwn(const FPackRef& Pack, const AirHullOwn::Wear& Wear, int32 Under, double U, bool bCut)
	{
		TSharedPtr<FLaying, ESPMode::ThreadSafe> Laying = MakeShared<FLaying, ESPMode::ThreadSafe>();
		Laying->Done = AirBands::Aside([Filled = Laying, From = Pack, Worn = Wear, Under, U, bCut]()
		{
			const double Began = FPlatformTime::Seconds();
			AirHullOwn::Lay(From->Hull, From->Skin, Worn, Under, Filled->Ink);
			AirHullOwn::Lay(From->Hull, From->Skin, Worn, Under, Filled->Far, AirHullPack::FarInkBend, AirHullPack::FarInkEdge);
			Filled->Filled = FillInk(Filled->Ink, Filled->Far, FFrame{ FVector::ZeroVector, U });
			if (bCut)
			{
				CutInk(*Filled);
			}
			Filled->Ms = 1000.0 * (FPlatformTime::Seconds() - Began);
		});
		return Laying;
	}

	TUniquePtr<AirHullTear::Torn> TearApart(const FPackRef& Pack)
	{
		if (!Pack.IsValid())
		{
			return nullptr;
		}
		// (each thread fills its own level of every part and break: nothing is shared but what they read)
		TUniquePtr<AirHullTear::Torn> Torn = MakeUnique<AirHullTear::Torn>();
		ParallelFor(Levels, [&Torn, &Pack](int32 L) { AirHullTear::TearLevel(Pack->Hull, L, *Torn); });
		AirHullTear::Finish(*Torn);
		return Torn;
	}

	TSharedPtr<FTearing, ESPMode::ThreadSafe> TearAside(const FPackRef& Pack, const FFrame& Frame)
	{
		TSharedPtr<FTearing, ESPMode::ThreadSafe> Tearing = MakeShared<FTearing, ESPMode::ThreadSafe>();
		// (a thread of its own, not one of the painters': those are at the ground until the black lifts, and this has to be
		// done before it does. The thread holds what it reads and what it fills, as Lay's)
		Tearing->Done = AsyncThread([Filled = Tearing, From = Pack, Where = Frame]()
		{
			const double Began = FPlatformTime::Seconds();
			Filled->Torn = TearApart(From);
			if (Filled->Torn.IsValid())
			{
				for (int32 K = 0; K < AirHullTear::Parts + AirHullTear::Breaks * 2; ++K)
				{
					TArray<const AirHullPack::Group*> Groups;
					if (K >= AirHullTear::Parts)
					{
						Groups.Add(&Filled->Torn->Shows[(K - AirHullTear::Parts) / 2][(K - AirHullTear::Parts) % 2]);
					}
					else
					{
						Groups.Add(&Filled->Torn->Of[K]);
						// (her doors, turrets and hand guns, at rest, on the part each of them is on)
						for (const AirHullPack::Group& Each : From->Hull.Groups)
						{
							if (Each.Name != "body" && AirHullTear::PartOf({ Each.Pivot[0], Each.Pivot[1], Each.Pivot[2] }) == K)
							{
								Groups.Add(&Each);
							}
						}
					}
					Filled->Pieces.Add(FillOf(Groups, Where, 24.0, true));
				}
			}
			Filled->Ms = 1000.0 * (FPlatformTime::Seconds() - Began);
		}, 8 * 1024 * 1024, TPri_BelowNormal);
		return Tearing;
	}

	TSharedPtr<FSooting, ESPMode::ThreadSafe> LaySoot(const FPackRef& Pack, int32 Engine, int32 Stage, const FFrame& Frame)
	{
		TSharedPtr<FSooting, ESPMode::ThreadSafe> Sooting = MakeShared<FSooting, ESPMode::ThreadSafe>();
		Sooting->Done = AirBands::Aside([Filled = Sooting, From = Pack, Where = Frame, Engine, Share = SootAt[FMath::Clamp(Stage, 0, SootStages)]]()
		{
			const double Began = FPlatformTime::Seconds();
			AirHullPack::Group Soot;
			AirHullTear::Soot(From->Hull, Engine, Share, Soot);
			// (filled here too, on this one thread: on the game's it held the picture for 26 ms, 81 at the most, 8 to 17 times
			// a battle; the Mac's logs of 23 and 24 December 2026)
			Filled->Filled = FillOf({ &Soot }, Where, 24.0, true, true);
			Filled->Ms = 1000.0 * (FPlatformTime::Seconds() - Began);
		});
		return Sooting;
	}

	TSharedPtr<FCutting, ESPMode::ThreadSafe> CutAside(const TSharedPtr<FLaying, ESPMode::ThreadSafe>& Laying, int32 Mask, double U)
	{
		TSharedPtr<FCutting, ESPMode::ThreadSafe> Cutting = MakeShared<FCutting, ESPMode::ThreadSafe>();
		// (the pool's threads, as the wreckage of any other aircraft (AirBattleWreck.inl) and not the painters': those may be at
		// a job of seconds, and her wing hangs on her until this is done)
		Cutting->Done = Async(EAsyncExecution::ThreadPool, [Filled = Cutting, From = Laying, Mask, U]()
		{
			const double Began = FPlatformTime::Seconds();
			AirHullPack::Ink Of, Far;
			for (int32 K = 0; K < AirHullTear::Parts; ++K)
			{
				if ((Mask >> K & 1) != 0)
				{
					AirHullTear::Join(Of, From->Cut[K]);
					AirHullTear::Join(Far, From->CutFar[K]);
				}
			}
			// (a scrap of paint too small for the coarser laying is the same at every level: a level with nothing in it is no mesh)
			Filled->Filled = FillInk(Of, Far.Triangles() > 0 ? Far : Of, FFrame{ FVector::ZeroVector, U }, true);
			Filled->Ms = 1000.0 * (FPlatformTime::Seconds() - Began);
		});
		return Cutting;
	}

	TSharedPtr<FInkFilled, ESPMode::ThreadSafe> FillInk(const AirHullPack::Ink& Near, const AirHullPack::Ink& Far, const FFrame& Frame, bool bCut)
	{
		TSharedPtr<FInkFilled, ESPMode::ThreadSafe> Filled = MakeShared<FInkFilled, ESPMode::ThreadSafe>();
		Filled->U = Frame.U;
		Filled->Of = LevelsOf(Levels);
		for (int32 L = 0; L < Levels; ++L)
		{
			for (int32 Kind = 0; Kind < Glass; ++Kind)
			{
				const AirHullPack::Ink::Laid& From = (L == 0 ? Near : Far).Of[Kind];
				Filled->Of[L].Add(Kind, static_cast<int32>(From.At.size()), From.Corners, [&From, &Frame, L](int32 I, FVector3f& At, FVector3f& Out, FVector3f& Along, float& Side, FVector2f& Uv, FColor& Colour)
				{
					const size_t K = static_cast<size_t>(I);
					At = FVector3f(Frame.Place(From.At[K] + From.Out[K] * AirHullPack::LiftOf(L, From.Over[K])));
					Out = FVector3f(Frame.Way(From.Out[K]));
					Along = FVector3f(Frame.Way(From.Along[K]));
					Side = From.Side[K];
					Uv = FVector2f(From.Uv[K * 2], From.Uv[K * 2 + 1]);
					Colour = FColor(From.Colour[K * 3], From.Colour[K * 3 + 1], From.Colour[K * 3 + 2], 255);
				}, bCut);
			}
		}
		Filled->Buffers = BuffersOf(Filled->Of);
		return Filled;
	}

	TSharedPtr<FFarLaying, ESPMode::ThreadSafe> LayFar(const FPackRef& Far, const FFrame& Frame, FPaint&& Earned, FPaint&& Marks, double Half, bool bTwoSheets)
	{
		TSharedPtr<FFarLaying, ESPMode::ThreadSafe> Laying = MakeShared<FFarLaying, ESPMode::ThreadSafe>();
		Laying->Done = AirBands::Aside([Into = Laying, From = Far, Where = Frame, Coat = MoveTemp(Earned), Stars = MoveTemp(Marks), Half, bTwoSheets]()
		{
			const double Began = FPlatformTime::Seconds();
			const std::vector<AirHullPack::Painted> Colours = PaintedOf(Coat, Where);
			std::vector<AirHullPack::Painted> Corners = PaintedOf(Stars, Where);
			AirHullPack::WaysOf(Corners);
			const std::vector<uint8_t> Coats = AirHullPack::CoatsUnder(Corners);
			TSharedPtr<FFarFilled, ESPMode::ThreadSafe> Filled = MakeShared<FFarFilled, ESPMode::ThreadSafe>();
			Filled->U = Where.U;
			Filled->Of = LevelsOf(AirFar::Levels, FarSlots);
			for (int32 L = 0; L < AirFar::Levels; ++L)
			{
				AirFar::Surface Laid[AirFar::Parts];
				AirFar::Make(From->Hull, L, Half, bTwoSheets, Colours, Corners, Coats, Laid);
				FHullLevel& Level = Filled->Of[L];
				for (int32 Part = 0; Part < AirFar::Parts; ++Part)
				{
					const AirFar::Surface& Each = Laid[Part];
					Level.Add(Part, static_cast<int32>(Each.At.size()), Each.Corners, [&Each, &Where](int32 I, FVector3f& At, FVector3f& Out, FVector3f& Along, float& Side, FVector2f& Uv, FColor& Colour)
					{
						const size_t K = static_cast<size_t>(I);
						At = FVector3f(Where.Place(Each.At[K]));
						Out = FVector3f(Where.Way(Each.Out[K]));
						// (her rivets are not read at these distances: any way across the facing will do)
						Along = FVector3f::CrossProduct(FMath::Abs(Out.Z) < 0.9f ? FVector3f::UpVector : FVector3f::ForwardVector, Out);
						Side = 1.0f;
						Uv = FVector2f(Each.Uv[K * 2], Each.Uv[K * 2 + 1]);
						Colour = FColor(Each.Colour[K * 4], Each.Colour[K * 4 + 1], Each.Colour[K * 4 + 2], Each.Colour[K * 4 + 3]);
					});
				}
				Into->Triangles[L] = Level.Triangles;
				Filled->Buffers.Add(BuffersOf(TArrayView<FHullLevel>(&Level, 1)));
			}
			Into->Filled = Filled;
			Into->Ms = 1000.0 * (FPlatformTime::Seconds() - Began);
		});
		return Laying;
	}

	UStaticMesh* FarMeshOf(UObject* Owner, const FFarLaying& Laid, int32 Level, const TArray<UMaterialInterface*>& Inks)
	{
		if (!Laid.Filled.IsValid() || !Laid.Filled->Of.IsValidIndex(Level))
		{
			return nullptr;
		}
		TArray<FHullLevel> One;
		One.Add(MoveTemp(Laid.Filled->Of[Level]));
		return HullMesh(Owner, TEXT("AirFarMesh"), One, Laid.Filled->Buffers[Level], Inks, Laid.Filled->U, FBox(ForceInit));
	}

	UStaticMesh* InkMeshOf(UObject* Owner, FInkFilled* Filled, const TArray<UMaterialInterface*>& Inks, const UStaticMesh* Body)
	{
		return Filled && Body ? HullMesh(Owner, TEXT("AirHullInk"), Filled->Of, Filled->Buffers, Inks, Filled->U, Body->GetBounds().GetBox()) : nullptr;
	}
}
