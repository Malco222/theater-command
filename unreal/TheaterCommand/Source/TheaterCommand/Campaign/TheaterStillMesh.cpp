#include "Campaign/TheaterStillMesh.h"

#include "Campaign/MapRuns.h"
#include "Campaign/TheaterSpeed.h"
#include "DynamicMeshBuilder.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "LocalVertexFactory.h"
#include "MaterialShared.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialRenderProxy.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveUniformShaderParametersBuilder.h"
#include "PrimitiveViewRelevance.h"
#include "RenderingThread.h"
#include "SceneInterface.h"
#include "SceneManagement.h"
#include "StaticMeshResources.h"
#include "TheaterCommand.h"
#include "UObject/UObjectIterator.h"

#include <atomic>
#include <memory>
#include <vector>

namespace
{
	// (Waste, 25 December 2026; the header tells it whole.) Read as a model is made: a model made before a change goes
	// on as it was made.
	TAutoConsoleVariable<int32> CVarLeanStill(
		TEXT("tc.Speed.LeanStill"), 0,
		TEXT("0 (as it comes): every still model keeps Unreal's editing copy of its points for life, 152 bytes a point, shown or not, and each new proxy of it turns every point into the chip's form again, as before. 1: the ground's tiles and the squares of towns and of woods made from now on give that copy back at the end of the frame they are laid in, and keep their points once, in the chip's form (56 bytes a point); shown, the chip gets them from there, and hidden, the chip gives its memory back as before. A square hidden and shown again is not turned over again. The same buffers filled by the same calls: the same picture. 2: so do the models of the armies, air groups and fleets, with their troops, camps and flags, and the aircraft parked on the airfields."));

	// (With tc.Speed.LeanStill.) A square hidden and shown again costs the game's side nothing: its buffers stand. But
	// the drawing thread sends every one of its points to the chip again in that frame, as it did before. The map
	// paces the squares it shows by their points (tc.Speed.ShowSpread), and that pacing held both costs down. So such
	// a square goes on counting there, at this share of its points.
	TAutoConsoleVariable<int32> CVarLeanStillResend(
		TEXT("tc.Speed.LeanStillResend"), 100,
		TEXT("With tc.Speed.LeanStill 1: how much of a square that is hidden and shown again counts in the pacing of squares newly shown (tc.Speed.ShowSpread), in hundredths of its points. 100 (as it comes): all of it, so the squares come so many a frame exactly as with the switch off and the drawing thread sends no more to the chip in a frame than before. 0: nothing, so all such squares come in the one frame: the game's side has no work for them, the drawing thread sends them all at once."));

	/** The kinds of still mesh (the names given to UTheaterStillMesh::Make) that give their editing copy back under
	 * tc.Speed.LeanStill: the map's largest, and the ones nothing reads back. Not the lines and works of the table,
	 * which the seam's keeper reads every time it looks (KeepSeamTwins, LayOverSeam), nor the rivers and the sides'
	 * wash, whose inks are changed in place. A kind joins this list or the next only when every reader of an editing
	 * copy has been looked at: tests/waste-lean-still.test.ts. */
	const TCHAR* const LeanKinds[] = { TEXT("LandTile"), TEXT("TownSquare"), TEXT("TownSquareFar"), TEXT("TreeSquare") };

	/** (26 December 2026.) The kinds that do too from tc.Speed.LeanStill 2 on: what the pieces on the map are made of
	 * (ArmyPiece.cpp, and an army in the field, CampaignTrueArmies.cpp), and the aircraft on the airfields. Each is laid
	 * once and then only moved, shown, hidden, shaded and given other inks until it is thrown away; but they are shown
	 * and hidden by the eye's height, over the whole world at once, and shaded by its nearness, and each time every point
	 * of them was turned over again. A fleet's wake, which is bent and faded point by point, is a plain procedural mesh
	 * and so none of these, and so is a body that carries one. */
	const TCHAR* const LeanPieceKinds[] = { TEXT("Body"), TEXT("Hull"), TEXT("Troops"), TEXT("TroopsFine"), TEXT("TroopGround"), TEXT("TroopRing"), TEXT("Walker"),
		TEXT("Camp"), TEXT("Flock"), TEXT("FarEarth"), TEXT("Mast"), TEXT("Cloth"), TEXT("ParkedPlanes") };

	bool GivesBack(const TCHAR* Kind)
	{
		for (const TCHAR* Lean : LeanKinds)
		{
			if (FCString::Strcmp(Kind, Lean) == 0)
			{
				return true;
			}
		}
		if (CVarLeanStill.GetValueOnGameThread() >= 2)
		{
			for (const TCHAR* Lean : LeanPieceKinds)
			{
				if (FCString::Strcmp(Kind, Lean) == 0)
				{
					return true;
				}
			}
		}
		return false;
	}

	// (Waste, 26 December 2026; Campaign/MapRuns.h tells it whole.) Read as a model's proxy is made, and between 1 and 2
	// again in every frame, so that one launch can hold the two against each other.
	TAutoConsoleVariable<int32> CVarMapRuns(
		TEXT("tc.Speed.MapRuns"), 0,
		TEXT("0 (as it comes): the campaign map's rivers, frontiers, railways, field works and buildings are sent to the graphics chip whole in every frame, wherever the eye looks, as before. 1: only the stretches of them that may be in the picture. 2: made ready for that and sent whole, to hold against 1 in a running game (turn between 1 and 2 at any time; to and from 0 before the map is laid, so at the start)."),
		ECVF_RenderThreadSafe);

	/** The kinds of still mesh that tc.Speed.MapRuns is for: one model each over the whole world, laid flat on the table,
	 * throwing no shadow. Not the squares (LeanKinds), which Unreal leaves out one by one. */
	const TCHAR* const RunKinds[] = { TEXT("Borders"), TEXT("Rivers"), TEXT("RiverDamp"), TEXT("Railways"), TEXT("Works"), TEXT("Buildings"), TEXT("OverSeam") };

	bool ByRuns(const FString& Kind)
	{
		for (const TCHAR* Each : RunKinds)
		{
			if (FCString::Strcmp(*Kind, Each) == 0)
			{
				return true;
			}
		}
		return false;
	}

	/** What tc.Speed.MapRuns has saved since it was last told (the drawing thread's own; told every half minute). */
	struct FRunsTold
	{
		std::atomic<int64> Whole{ 0 }, Sent{ 0 }, Draws{ 0 }, Models{ 0 };
		std::atomic<uint64> Took{ 0 };
		std::atomic<double> Since{ 0.0 };
	};
	FRunsTold RunsTold;

	void TellRuns(int64 Whole, int64 Sent, int64 Draws, uint64 Took)
	{
		RunsTold.Whole += Whole;
		RunsTold.Sent += Sent;
		RunsTold.Draws += Draws;
		RunsTold.Took += Took;
		++RunsTold.Models;
		const double Now = FPlatformTime::Seconds();
		double Since = RunsTold.Since.load();
		// (a first line a second after the first picture, then one every half minute)
		if (Since == 0.0)
		{
			RunsTold.Since.compare_exchange_strong(Since, Now - 29.0);
			return;
		}
		if (Now - Since < 30.0 || !RunsTold.Since.compare_exchange_strong(Since, Now))
		{
			return;
		}
		const int64 Models = RunsTold.Models.exchange(0), Of = RunsTold.Whole.exchange(0), Were = RunsTold.Sent.exchange(0), In = RunsTold.Draws.exchange(0);
		const uint64 Cycles = RunsTold.Took.exchange(0);
		UE_LOG(LogTheater, Display, TEXT("Campaign map: only what is in the picture (tc.Speed.MapRuns 1): %.1f in a hundred of the whole-map models' triangles were sent, %.0f of %.0f a model, in %.1f draws a model, for %.3f ms a model on the drawing thread, over %lld times a model was drawn"),
			Of > 0 ? 100.0 * static_cast<double>(Were) / static_cast<double>(Of) : 0.0, static_cast<double>(Were) / static_cast<double>(Models), static_cast<double>(Of) / static_cast<double>(Models),
			static_cast<double>(In) / static_cast<double>(Models), 1000.0 * static_cast<double>(Cycles) * FPlatformTime::GetSecondsPerCycle64() / static_cast<double>(Models), Models);
	}

	/** A point of the editing copy in the chip's form, as the procedural mesh's own proxy converts it
	 * (ConvertProcMeshToDynMeshVertex). */
	void ToChipForm(const FProcMeshVertex& From, FDynamicMeshVertex& To)
	{
		To.Position = FVector3f(From.Position);
		To.Color = From.Color;
		To.TextureCoordinate[0] = FVector2f(From.UV0);
		To.TextureCoordinate[1] = FVector2f(From.UV1);
		To.TextureCoordinate[2] = FVector2f(From.UV2);
		To.TextureCoordinate[3] = FVector2f(From.UV3);
		To.TangentX = FVector3f(From.Tangent.TangentX);
		To.TangentZ = FVector3f(From.Normal);
		To.TangentZ.Vector.W = From.Tangent.bFlipTangentY ? -127 : 127;
	}

	/** (tc.Speed.LeanStill.) What ToChipForm made of a point, and no more: 56 bytes where the editing copy has 152 and
	 * the engine's own chip-form point, with room for eight texture places, 88. */
	struct FTheaterStillPoint
	{
		FVector3f Position;
		FVector2f TextureCoordinate[4];
		FPackedNormal TangentX;
		FPackedNormal TangentZ;
		FColor Color;
	};

	/** One section's buffers on the drawing thread, kept as the procedural mesh's own proxy keeps them. */
	struct FTheaterStillSection
	{
		explicit FTheaterStillSection(ERHIFeatureLevel::Type InFeatureLevel)
			: VertexFactory(InFeatureLevel, "FTheaterStillSection")
		{
		}

		FStaticMeshVertexBuffers VertexBuffers;
		FDynamicMeshIndexBuffer32 IndexBuffer;
		FLocalVertexFactory VertexFactory;
		int32 Users = 0; // (tc.Speed.LeanStill and KeepBeside; the drawing thread's: how many proxies in being draw from this section, where their model keeps it)
		MapRuns::FRuns Runs; // (tc.Speed.MapRuns: its list cut into runs as it was filled, and never after; empty where it is always drawn whole)
		bool bForRuns = false; // (whether it was filled for a model by runs: a short list is not cut for one either)
	};

	/** On the drawing thread: a section's buffers given back to the chip. What the buffers hold of the points
	 * themselves stays in them. */
	void OffChip(FTheaterStillSection* Section)
	{
		Section->VertexBuffers.PositionVertexBuffer.ReleaseResource();
		Section->VertexBuffers.StaticMeshVertexBuffer.ReleaseResource();
		Section->VertexBuffers.ColorVertexBuffer.ReleaseResource();
		Section->IndexBuffer.ReleaseResource();
		Section->VertexFactory.ReleaseResource();
	}

	/** On the drawing thread: a section's buffers given back to the chip, and the section gone. */
	void LetGo(FTheaterStillSection* Section)
	{
		OffChip(Section);
		delete Section;
	}

	/** (tc.Speed.LeanStill.) On the drawing thread: a section that was taken off the chip is sent to it again from
	 * what its buffers hold: what InitFromDynamicVertex has the drawing thread do when a section is first filled,
	 * done again (as Battle/ShipFineMesh.cpp does it for a ship's shape). */
	void OnChip(FRHICommandListImmediate& RHICmdList, FTheaterStillSection* Section)
	{
		Section->VertexBuffers.PositionVertexBuffer.InitResource(RHICmdList);
		Section->VertexBuffers.StaticMeshVertexBuffer.InitResource(RHICmdList);
		Section->VertexBuffers.ColorVertexBuffer.InitResource(RHICmdList);
		Section->IndexBuffer.InitResource(RHICmdList);
		FLocalVertexFactory::FDataType Data;
		Section->VertexBuffers.PositionVertexBuffer.BindPositionVertexBuffer(&Section->VertexFactory, Data);
		Section->VertexBuffers.StaticMeshVertexBuffer.BindTangentVertexBuffer(&Section->VertexFactory, Data);
		Section->VertexBuffers.StaticMeshVertexBuffer.BindPackedTexCoordVertexBuffer(&Section->VertexFactory, Data);
		Section->VertexBuffers.StaticMeshVertexBuffer.BindLightMapVertexBuffer(&Section->VertexFactory, Data, 0);
		Section->VertexBuffers.ColorVertexBuffer.BindColorVertexBuffer(&Section->VertexFactory, Data);
		Section->VertexFactory.SetData(RHICmdList, Data);
		Section->VertexFactory.InitResource(RHICmdList);
	}

	/** (tc.Speed.LeanStill.) The last holder of a kept section has gone, on whatever thread that was: a proxy thrown
	 * away on the drawing thread, or the model itself (laid again, cleared, destroyed) on the game thread or where
	 * its render state is made, from where the letting go is sent to the drawing thread. It comes there after the
	 * orders that filled the buffers, which were sent first. */
	void LetGoWhereDrawn(FTheaterStillSection* Section)
	{
		if (IsInRenderingThread())
		{
			LetGo(Section);
		}
		else
		{
			ENQUEUE_RENDER_COMMAND(TheaterStillLetGo)([Section](FRHICommandListImmediate&)
			{
				LetGo(Section);
			});
		}
	}

	/** (tc.Speed.LeanStill.) A new proxy draws from a section its model keeps: the drawing thread counts it, and sends
	 * the section to the chip again if it had been taken off. Sent after the orders that first filled the section, so
	 * a section just filled is found on the chip. The order holds the section too, so it is there when the order comes. */
	void TakeUp(const std::shared_ptr<FTheaterStillSection>& Section)
	{
		ENQUEUE_RENDER_COMMAND(TheaterStillTakeUp)([Section](FRHICommandListImmediate& RHICmdList)
		{
			if (Section->Users++ == 0 && !Section->VertexFactory.IsInitialized())
			{
				OnChip(RHICmdList, Section.get());
			}
		});
	}

	/** (tc.Speed.LeanStill.) Whether a section's editing copy has been given back: no point and no corner left, and
	 * still the box round them that the model's bounds are made of. Nothing else leaves a section so: one that was
	 * never filled or has been cleared has no box (FProcMeshSection::Reset), and one laid again has its points. */
	bool GivenBack(const FProcMeshSection& Section)
	{
		return Section.ProcVertexBuffer.Num() == 0 && Section.ProcIndexBuffer.Num() == 0 && Section.SectionLocalBox.IsValid != 0;
	}

	/** (UTheaterStillMesh::KeepBeside.) Whether a section is as it was when buffers were filled from it: the mark is set
	 * then, on the flag that its box has beside it, which the engine asks only for being 0 or not. Whatever lays a section,
	 * and whatever clears one, empties the box first (FProcMeshSection::Reset) and with the first point sets the flag to
	 * 1. So a section that has changed is known by itself, whoever changed it; and should the flag ever hold only a yes or
	 * a no, no section is known as unchanged, and every one is turned over again each time, as before. */
	constexpr uint8 AsFilled = 2;
	bool IsAsFilled(const FProcMeshSection& Section)
	{
		return Section.SectionLocalBox.IsValid == AsFilled;
	}
}

/** (tc.Speed.LeanStill.) What a still mesh keeps of the sections whose editing copy it has given back, or, for a model
 * told so by KeepBeside, of every section beside its editing copy. Looked at and changed only where the model itself is:
 * on the game thread, and where its render state and its proxy are made. */
struct FTheaterStillKeeps
{
	bool bBeside = false; // (UTheaterStillMesh::KeepBeside: the editing copy stays, and nothing is ever set aside)

	/** A section is kept in one of two forms. Until it is first shown: its points set aside in the chip's form, and
	 * its corners. From then on: the buffers themselves, which hold the same, on the chip while a proxy draws from
	 * them and off it while none does. */
	struct FKept
	{
		TArray<FTheaterStillPoint> Aside;
		TArray<uint32> AsideCorners;
		std::shared_ptr<FTheaterStillSection> Section; // (the proxies drawn from it hold it too, and the last holder lets it go)
		int32 Points = 0;
		int32 Corners = 0;

		bool Is() const
		{
			return Section || Aside.Num() > 0;
		}
	};
	std::vector<FKept> Sections; // (by the section's number; nothing kept where Is() says no)

	/** Whether what is kept of a section is of the section as it is now. */
	bool Holds(const FProcMeshSection& Section) const
	{
		return bBeside ? IsAsFilled(Section) : GivenBack(Section);
	}

	/** What is kept of a section that has since been cleared or laid again, or that the model no longer has, is let go. */
	void Tidy(UProceduralMeshComponent& Of)
	{
		const size_t Count = static_cast<size_t>(Of.GetNumSections());
		if (Sections.size() > Count)
		{
			Sections.resize(Count);
		}
		for (size_t Index = 0; Index < Sections.size(); ++Index)
		{
			const FProcMeshSection* Source = Of.GetProcMeshSection(static_cast<int32>(Index));
			if (Sections[Index].Is() && !(Source && Holds(*Source)))
			{
				Sections[Index] = FKept();
			}
		}
	}

	/** Every section that still has its editing copy and can be drawn is set aside in the chip's form, and the editing
	 * copy given back. Not a section that something may be stood on or hit: its points are read again whenever the
	 * model's collision is worked out. */
	void PutAside(UProceduralMeshComponent& Of)
	{
		Tidy(Of);
		const int32 Count = Of.GetNumSections();
		Sections.resize(static_cast<size_t>(Count));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FProcMeshSection* Source = Of.GetProcMeshSection(Index);
			FKept& Kept = Sections[static_cast<size_t>(Index)];
			if (!Source || Kept.Is() || Source->bEnableCollision || Source->ProcIndexBuffer.Num() == 0 || Source->ProcVertexBuffer.Num() == 0)
			{
				continue;
			}
			Kept.Points = Source->ProcVertexBuffer.Num();
			Kept.Corners = Source->ProcIndexBuffer.Num();
			Kept.Aside.SetNumUninitialized(Kept.Points);
			for (int32 Point = 0; Point < Kept.Points; ++Point)
			{
				FDynamicMeshVertex Turned;
				ToChipForm(Source->ProcVertexBuffer[Point], Turned);
				FTheaterStillPoint& To = Kept.Aside[Point];
				To.Position = Turned.Position;
				To.TextureCoordinate[0] = Turned.TextureCoordinate[0];
				To.TextureCoordinate[1] = Turned.TextureCoordinate[1];
				To.TextureCoordinate[2] = Turned.TextureCoordinate[2];
				To.TextureCoordinate[3] = Turned.TextureCoordinate[3];
				To.TangentX = Turned.TangentX;
				To.TangentZ = Turned.TangentZ;
				To.Color = Turned.Color;
			}
			Kept.AsideCorners = MoveTemp(Source->ProcIndexBuffer);
			Source->ProcVertexBuffer.Empty();
			Source->ProcIndexBuffer.Empty();
		}
	}

	/** How many points of section Index are still to be turned over or filled into buffers on the game's side when the
	 * model is next shown: none of a section whose buffers stand. */
	int32 Owed(UProceduralMeshComponent& Of, int32 Index) const
	{
		const FProcMeshSection* Source = Of.GetProcMeshSection(Index);
		if (!Source)
		{
			return 0;
		}
		if (Source->ProcVertexBuffer.Num() > 0)
		{
			return bBeside && Stands(Index, *Source) ? 0 : Source->ProcVertexBuffer.Num();
		}
		// (what is set aside counts only while it is of the section as it is now: Tidy may not have come by yet)
		return static_cast<size_t>(Index) < Sections.size() && GivenBack(*Source) ? Sections[static_cast<size_t>(Index)].Aside.Num() : 0;
	}

	/** Whether buffers stand that hold section Index, which is Source, as it is now. */
	bool Stands(int32 Index, const FProcMeshSection& Source) const
	{
		return static_cast<size_t>(Index) < Sections.size() && Sections[static_cast<size_t>(Index)].Section && Holds(Source);
	}
};

namespace
{

	/**
	 * The procedural mesh's proxy with its drawing moved from GetDynamicMeshElements (every frame, every view, every
	 * shadow) to DrawStaticElements (once, when the proxy is made): the same buffers, filled the same way, the same
	 * vertex factory, the same materials and the same view relevance, but static where it was dynamic.
	 */
	class FTheaterStillProxy final : public FPrimitiveSceneProxy
	{
	public:
		virtual SIZE_T GetTypeHash() const override
		{
			static size_t UniquePointer;
			return reinterpret_cast<size_t>(&UniquePointer);
		}

		FTheaterStillProxy(UTheaterStillMesh* Component, bool bKeptShade)
			: FPrimitiveSceneProxy(Component)
			, MaterialRelevance(Component->GetMaterialRelevance(GetScene().GetShaderPlatform()))
			, bTurns(Component->bTurns)
		{
			// (tc.Speed.MapRuns.) Not a model that throws a shadow, whose stretches out of the picture may still throw one
			// into it, nor one whose material moves its points out of their boxes.
			bByRuns = CVarMapRuns.GetValueOnAnyThread() != 0 && !Component->CastShadow && !MaterialRelevance.bUsesWorldPositionOffset
				&& !MaterialRelevance.bUsesDisplacement && ByRuns(Component->GetFName().GetPlainNameString());

			// (as the procedural mesh's own proxy: the sections' drawing orders use this proxy's own uniform buffer, so a
			// move only updates that buffer and the kept orders stand)
			bStaticElementsAlwaysUseProxyPrimitiveUniformBuffer = true;

			// (Speed, 24 December 2026: tc.Speed.StillShade.) A proxy says whether its shape can change while it stands
			// ("deformable"), and says yes unless told otherwise. Unreal's kept shadows let go, every frame, of every
			// page under a model that says yes and draw it again there with all that moves (the virtual shadow maps'
			// OnPrimitiveRendered): right for a skinned man; for these models it meant that the shadows under the
			// whole table were drawn afresh every frame. A still mesh's points cannot change under its proxy (no
			// UpdateMeshSection, no SetMeshSectionVisible: the header), so it says no, as a stored model's proxy does.
			// Its shadow is then let go only when it is made, moved, shown, hidden or thrown away, which Unreal hears
			// of by itself, and kept between. Not where a material moves the points or cuts the shape out: that may
			// change with time or with a parameter and nobody hears of it, so such a mesh says yes, as before; nor where the
			// model's sections turn under its proxy (MakeTurning).
			if (bKeptShade)
			{
				bHasDeformableMesh = bTurns || MaterialRelevance.bUsesWorldPositionOffset || MaterialRelevance.bUsesDisplacement
					|| MaterialRelevance.bUsesPixelDepthOffset || MaterialRelevance.bMasked;
			}

			const ERHIFeatureLevel::Type ChipLevel = GetScene().GetFeatureLevel();
			const int32 Count = Component->GetNumSections();
			// (tc.Speed.LeanStill: nullptr for a model that keeps its editing copy, and then all is as before)
			FTheaterStillKeeps* const Lean = Component->Keeps;
			if (Lean)
			{
				Lean->Tidy(*Component);
				Lean->Sections.resize(static_cast<size_t>(Count));
			}
			Sections.resize(static_cast<size_t>(Count));
			for (int32 Index = 0; Index < Count; ++Index)
			{
				FProcMeshSection* Source = Component->GetProcMeshSection(Index);
				FDrawn& Drawn = Sections[static_cast<size_t>(Index)];
				FTheaterStillKeeps::FKept* Kept = Lean ? &Lean->Sections[static_cast<size_t>(Index)] : nullptr;
				if (Kept && Kept->Section && Lean->bBeside && bByRuns && !Kept->Section->bForRuns)
				{
					*Kept = FTheaterStillKeeps::FKept(); // (tc.Speed.MapRuns has been turned from 0 since: filled once more, and cut)
				}
				if (Kept && Kept->Section)
				{
					// (its buffers stand, filled when it was first shown, and its editing copy is given back, or is the one
					// they were filled from: Tidy has seen to it that what is kept is of the section as it is now. Nothing to
					// turn over, nothing to fill, and its list is cut into runs already.)
					Drawn.Kept = Kept->Section;
					Drawn.Section = Drawn.Kept.get();
				}
				else
				{
					const bool bAside = Kept && Kept->Aside.Num() > 0;
					if (!bAside && (!Source || Source->ProcIndexBuffer.Num() == 0 || Source->ProcVertexBuffer.Num() == 0))
					{
						continue;
					}
					FTheaterStillSection* Made = new FTheaterStillSection(ChipLevel);
					TArray<FDynamicMeshVertex> Vertices;
					if (bAside)
					{
						// (tc.Speed.LeanStill: set aside in the chip's form when it was laid, by ToChipForm as below)
						Vertices.SetNumUninitialized(Kept->Aside.Num());
						for (int32 Point = 0; Point < Vertices.Num(); ++Point)
						{
							const FTheaterStillPoint& From = Kept->Aside[Point];
							FDynamicMeshVertex& To = Vertices[Point];
							To.Position = From.Position;
							To.Color = From.Color;
							To.TextureCoordinate[0] = From.TextureCoordinate[0];
							To.TextureCoordinate[1] = From.TextureCoordinate[1];
							To.TextureCoordinate[2] = From.TextureCoordinate[2];
							To.TextureCoordinate[3] = From.TextureCoordinate[3];
							To.TangentX = From.TangentX;
							To.TangentZ = From.TangentZ;
						}
						Made->IndexBuffer.Indices = MoveTemp(Kept->AsideCorners);
						Kept->Aside.Empty();
						Kept->AsideCorners.Empty();
					}
					else
					{
						// The points, as the procedural mesh's proxy converts them (ConvertProcMeshToDynMeshVertex).
						Vertices.SetNumUninitialized(Source->ProcVertexBuffer.Num());
						for (int32 Point = 0; Point < Vertices.Num(); ++Point)
						{
							ToChipForm(Source->ProcVertexBuffer[Point], Vertices[Point]);
						}
						Made->IndexBuffer.Indices = Source->ProcIndexBuffer;
					}
					Made->VertexBuffers.InitFromDynamicVertex(&Made->VertexFactory, Vertices, 4);
					BeginInitResource(&Made->VertexBuffers.PositionVertexBuffer);
					BeginInitResource(&Made->VertexBuffers.StaticMeshVertexBuffer);
					BeginInitResource(&Made->VertexBuffers.ColorVertexBuffer);
					BeginInitResource(&Made->IndexBuffer);
					BeginInitResource(&Made->VertexFactory);
					Drawn.Section = Made;
					Made->bForRuns = bByRuns;
					if (bByRuns)
					{
						Made->Runs = MapRuns::Cut(Made->IndexBuffer.Indices.GetData(), static_cast<uint32>(Made->IndexBuffer.Indices.Num() / 3), &Vertices.GetData()->Position, sizeof(FDynamicMeshVertex));
					}

					// (tc.Speed.LeanStill.) The buffers hold all of it now, so the editing copy goes back, and the
					// buffers are the model's to keep for its next proxy. Not a section that something may be stood on
					// or hit: its points are read again whenever the model's collision is worked out.
					if (Kept && Lean->bBeside)
					{
						// (KeepBeside: the same buffers kept, and the editing copy with them, marked as what they hold)
						Kept->Points = Source->ProcVertexBuffer.Num();
						Kept->Corners = Source->ProcIndexBuffer.Num();
						Source->SectionLocalBox.IsValid = AsFilled;
						Kept->Section = std::shared_ptr<FTheaterStillSection>(Made, &LetGoWhereDrawn);
						Drawn.Kept = Kept->Section;
					}
					else if (bAside || (Kept && !Source->bEnableCollision))
					{
						if (!bAside)
						{
							Kept->Points = Source->ProcVertexBuffer.Num();
							Kept->Corners = Source->ProcIndexBuffer.Num();
							Source->ProcVertexBuffer.Empty();
							Source->ProcIndexBuffer.Empty();
						}
						Kept->Section = std::shared_ptr<FTheaterStillSection>(Made, &LetGoWhereDrawn);
						Drawn.Kept = Kept->Section;
					}
				}
				if (Drawn.Kept)
				{
					TakeUp(Drawn.Kept);
				}
				Drawn.Material = Component->GetMaterial(Index);
				if (!Drawn.Material)
				{
					Drawn.Material = UMaterial::GetDefaultMaterial(MD_Surface);
				}
				Drawn.bVisible = Source->bSectionVisible;
			}
		}

		virtual ~FTheaterStillProxy() override
		{
			for (const FDrawn& Each : Sections)
			{
				// (This proxy's own are let go here, as before. One that its model keeps too is taken off the chip when
				// the last proxy drawing from it goes, as before, but is not thrown away: it goes with its last
				// holder, here or there: LetGoWhereDrawn.)
				if (Each.Section && !Each.Kept)
				{
					LetGo(Each.Section);
				}
				else if (Each.Section && --Each.Section->Users == 0)
				{
					OffChip(Each.Section);
				}
			}
		}

		/** (UTheaterStillMesh::ShowSection.) On the drawing thread. */
		void Show(int32 Index, bool bShown)
		{
			if (static_cast<size_t>(Index) < Sections.size())
			{
				Sections[static_cast<size_t>(Index)].bVisible = bShown;
			}
		}

		/** (UTheaterStillMesh::PaintAgain.) On the drawing thread: a section's inks from now on, its points as they are. */
		void Paint(FRHICommandListBase& RHICmdList, int32 Index, const TArray<FColor>& Inks)
		{
			FTheaterStillSection* Section = static_cast<size_t>(Index) < Sections.size() ? Sections[static_cast<size_t>(Index)].Section : nullptr;
			if (!Section || static_cast<uint32>(Inks.Num()) != Section->VertexBuffers.PositionVertexBuffer.GetNumVertices())
			{
				return; // (the section has been laid again since: its new proxy has the new inks)
			}
			const uint32 Bytes = static_cast<uint32>(Inks.Num()) * sizeof(FColor);
			FRHIBuffer* Buffer = Section->VertexBuffers.ColorVertexBuffer.VertexBufferRHI;
			void* To = RHICmdList.LockBuffer(Buffer, 0, Bytes, RLM_WriteOnly);
			FMemory::Memcpy(To, Inks.GetData(), Bytes);
			RHICmdList.UnlockBuffer(Buffer);
		}

		/** Each shown section, handed over once: Unreal keeps its drawing orders for every pass until the proxy goes. */
		virtual void DrawStaticElements(FStaticPrimitiveDrawInterface* PDI) override
		{
			if (bTurns)
			{
				return; // (its sections come and go under its proxy: it is drawn afresh every frame, as a procedural mesh is)
			}
			int32 Shown = 0;
			for (const FDrawn& Each : Sections)
			{
				Shown += Each.Section && Each.bVisible ? 1 : 0;
			}
			PDI->ReserveMemoryForMeshes(Shown);
			for (const FDrawn& Each : Sections)
			{
				if (!Each.Section || !Each.bVisible)
				{
					continue;
				}
				const FTheaterStillSection* Section = Each.Section;
				// (the batch the procedural mesh's proxy makes each frame, made once; its primitive uniform buffer is left
				// to the scene, which gives a static batch the proxy's own)
				FMeshBatch Mesh;
				FMeshBatchElement& Element = Mesh.Elements[0];
				Element.IndexBuffer = &Section->IndexBuffer;
				Element.FirstIndex = 0;
				Element.NumPrimitives = Section->IndexBuffer.Indices.Num() / 3;
				Element.MinVertexIndex = 0;
				Element.MaxVertexIndex = Section->VertexBuffers.PositionVertexBuffer.GetNumVertices() - 1;
				Mesh.VertexFactory = &Section->VertexFactory;
				Mesh.MaterialRenderProxy = Each.Material->GetRenderProxy();
				Mesh.ReverseCulling = IsLocalToWorldDeterminantNegative();
				Mesh.Type = PT_TriangleList;
				Mesh.DepthPriorityGroup = SDPG_World;
				Mesh.bCanApplyViewModeOverrides = false;
				Mesh.LODIndex = 0; // (one level of detail, always drawn)
				PDI->DrawMesh(Mesh, FLT_MAX);
			}
		}

		/**
		 * (tc.Speed.MapRuns 1, and a model whose sections turn.) The sections drawn for this frame alone, as the procedural
		 * mesh's own proxy draws them; with the switch at 1 only the stretches that may be in each view's picture.
		 */
		virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily& ViewFamily, uint32 VisibilityMap, FMeshElementCollector& Collector) const override
		{
			// (the boxes are in the model's own measure: a model that is turned or grown is drawn whole)
			const FMatrix& Stands = GetLocalToWorld();
			const FVector Offset = Stands.GetOrigin();
			const bool bPicked = bByRuns && CVarMapRuns.GetValueOnAnyThread() == 1 && Stands.Equals(FTranslationMatrix(Offset), 1.0e-4);
			const bool bWireframe = AllowDebugViewmodes() && ViewFamily.EngineShowFlags.Wireframe;
			FColoredMaterialRenderProxy* Lines = nullptr;
			if (bWireframe)
			{
				Lines = new FColoredMaterialRenderProxy(GEngine->WireframeMaterial ? GEngine->WireframeMaterial->GetRenderProxy() : nullptr, FLinearColor(0.0f, 0.5f, 1.0f));
				Collector.RegisterOneFrameMaterialProxy(Lines);
			}
			std::vector<MapRuns::FStretch> Stretches;
			for (int32 Index = 0; Index < Views.Num(); ++Index)
			{
				if (!(VisibilityMap & (1u << Index)))
				{
					continue;
				}
				const uint64 Began = FPlatformTime::Cycles64();
				int64 Whole = 0, Sent = 0, Draws = 0;
				const FConvexVolume& Edges = Views[Index]->ViewFrustum;
				const FVector Eye = Views[Index]->ViewMatrices.GetViewOrigin();
				// (each box a little larger, by two thousandths of its distance: some four pixels. The picture is shaken by
				// half a pixel from frame to frame, for smooth edges, and its edges here are those of the still one.)
				auto Seen = [&Edges, &Eye, &Offset](const MapRuns::FBounds& Box)
				{
					const FVector Middle(0.5 * (Box.Min[0] + Box.Max[0]) + Offset.X, 0.5 * (Box.Min[1] + Box.Max[1]) + Offset.Y, 0.5 * (Box.Min[2] + Box.Max[2]) + Offset.Z);
					const double Room = 0.1 + 0.002 * FVector::Dist(Middle, Eye);
					return Edges.IntersectBox(Middle, FVector(0.5 * (Box.Max[0] - Box.Min[0]) + Room, 0.5 * (Box.Max[1] - Box.Min[1]) + Room, 0.5 * (Box.Max[2] - Box.Min[2]) + Room));
				};
				const FDynamicPrimitiveUniformBuffer* Uniforms = nullptr;
				for (const FDrawn& Each : Sections)
				{
					if (!Each.Section || !Each.bVisible)
					{
						continue;
					}
					const uint32 Triangles = static_cast<uint32>(Each.Section->IndexBuffer.Indices.Num() / 3);
					if (bPicked && Each.Section->Runs.Is())
					{
						Sent += MapRuns::Pick(Each.Section->Runs, Seen, Stretches);
					}
					else
					{
						Stretches.assign(1, MapRuns::FStretch{ 0, Triangles });
						Sent += Triangles;
					}
					Whole += Triangles;
					Draws += static_cast<int64>(Stretches.size());
					for (const MapRuns::FStretch& Its : Stretches)
					{
						if (!Uniforms)
						{
							FDynamicPrimitiveUniformBuffer& Made = Collector.AllocateOneFrameResource<FDynamicPrimitiveUniformBuffer>();
							FPrimitiveUniformShaderParametersBuilder Builder;
							BuildUniformShaderParameters(Builder);
							Made.Set(Collector.GetRHICommandList(), Builder);
							Uniforms = &Made;
						}
						// (the batch the procedural mesh's proxy makes for a section, of these triangles of it; Unreal draws the
						// batches of a see-through model in the order they are handed over)
						FMeshBatch& Mesh = Collector.AllocateMesh();
						FMeshBatchElement& Element = Mesh.Elements[0];
						Element.PrimitiveUniformBufferResource = &Uniforms->UniformBuffer;
						Element.IndexBuffer = &Each.Section->IndexBuffer;
						Element.FirstIndex = Its.First * 3u;
						Element.NumPrimitives = Its.Count;
						Element.MinVertexIndex = 0;
						Element.MaxVertexIndex = Each.Section->VertexBuffers.PositionVertexBuffer.GetNumVertices() - 1;
						Mesh.bWireframe = bWireframe;
						Mesh.VertexFactory = &Each.Section->VertexFactory;
						Mesh.MaterialRenderProxy = Lines ? Lines : Each.Material->GetRenderProxy();
						Mesh.ReverseCulling = IsLocalToWorldDeterminantNegative();
						Mesh.Type = PT_TriangleList;
						Mesh.DepthPriorityGroup = SDPG_World;
						Mesh.bCanApplyViewModeOverrides = false;
						Collector.AddMesh(Index, Mesh);
					}
				}
				if (bPicked)
				{
					TellRuns(Whole, Sent, Draws, FPlatformTime::Cycles64() - Began);
				}
			}
		}

		virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
		{
			// (tc.Speed.MapRuns 1: this frame's own drawing in place of the kept one, as Unreal's stored models change
			// between the two from frame to frame. A model whose sections turn is never drawn the kept way.)
			const bool bAfresh = bTurns || (bByRuns && CVarMapRuns.GetValueOnAnyThread() == 1);
			// (the procedural mesh's own relevance, with static drawing in place of dynamic)
			FPrimitiveViewRelevance Result;
			Result.bDrawRelevance = IsShown(View);
			Result.bShadowRelevance = IsShadowCast(View);
			Result.bStaticRelevance = !bAfresh;
			Result.bDynamicRelevance = bAfresh;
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
		/** A section as this proxy draws it. */
		struct FDrawn
		{
			FTheaterStillSection* Section = nullptr; // (nullptr: an empty section, nothing drawn)
			std::shared_ptr<FTheaterStillSection> Kept; // (tc.Speed.LeanStill and KeepBeside: set where the model keeps these buffers too; then they are not this proxy's alone to let go)
			UMaterialInterface* Material = nullptr;
			bool bVisible = true; // (the drawing thread's, once the proxy is made: Show)
		};
		std::vector<FDrawn> Sections;
		FMaterialRelevance MaterialRelevance;
		const bool bTurns; // (UTheaterStillMesh::MakeTurning)
		bool bByRuns = false; // (tc.Speed.MapRuns was not 0 as this was made, and the model is one it is for)
	};
}

UTheaterStillMesh::UTheaterStillMesh(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

FPrimitiveSceneProxy* UTheaterStillMesh::CreateSceneProxy()
{
	// (tc.Speed.LeanStill.) A model that gives its editing copy back is drawn as a still mesh whatever
	// tc.Speed.StillMeshes says: the old way would find nothing to draw.
	// (Nor may one whose sections turn be handed to the engine's own proxy: ShowSection and PaintAgain speak to ours.)
	// (One that keeps its buffers beside the editing copy, KeepBeside, has all that the old way reads.)
	if (!TheaterSpeed::StillMeshes() && (!Keeps || Keeps->bBeside) && !bTurns)
	{
		return Super::CreateSceneProxy();
	}
	const bool bKeptShade = TheaterSpeed::StillShade();
	// (Speed log: how many still models are handed to the draw thread in a frame, and their points. This is done at the
	// frame's end, outside every timed job; where it is done on the game thread, it is timed here as one. A section
	// whose buffers stand (tc.Speed.LeanStill) counts no points here, and rightly: none of it is turned over or filled.)
	if (TheaterSpeed::IsLogging())
	{
		int32 Points = 0;
		for (int32 Index = 0; Index < GetNumSections(); ++Index)
		{
			const FProcMeshSection* Section = GetProcMeshSection(Index);
			Points += Keeps ? Keeps->Owed(*this, Index) : Section ? Section->ProcVertexBuffer.Num() : 0;
		}
		TheaterSpeed::NoteMade(TheaterSpeed::EMade::StillModels);
		TheaterSpeed::NoteMade(TheaterSpeed::EMade::StillPoints, Points);
		TheaterSpeed::NoteStillKind(FName(*GetFName().GetPlainNameString()), Points); // ("LandTile_12" is of the kind "LandTile")
		if (IsInGameThread())
		{
			THEATER_SPEED_SCOPE(StillModelHandOver);
			return new FTheaterStillProxy(this, bKeptShade);
		}
	}
	return new FTheaterStillProxy(this, bKeptShade);
}

UTheaterStillMesh* UTheaterStillMesh::Make(UObject* Outer, const TCHAR* Kind)
{
	UTheaterStillMesh* Made = NewObject<UTheaterStillMesh>(Outer, MakeUniqueObjectName(Outer, UTheaterStillMesh::StaticClass(), FName(Kind)));
	if (CVarLeanStill.GetValueOnGameThread() != 0 && GivesBack(Kind))
	{
		Made->Keeps = new FTheaterStillKeeps();
	}
	return Made;
}

UTheaterStillMesh* UTheaterStillMesh::MakeTurning(UObject* Outer, const TCHAR* Kind)
{
	if (CVarMapRuns.GetValueOnGameThread() == 0)
	{
		return nullptr;
	}
	UTheaterStillMesh* Made = Make(Outer, Kind);
	Made->bTurns = true;
	return Made;
}

void UTheaterStillMesh::KeepBeside(UProceduralMeshComponent* Mesh, bool bKeep)
{
	UTheaterStillMesh* Still = Cast<UTheaterStillMesh>(Mesh);
	if (!Still || Still->bTurns || (Still->Keeps && !Still->Keeps->bBeside) || (Still->Keeps != nullptr) == bKeep)
	{
		return; // (nothing to change; or a model whose sections turn in their buffers, or one that has given its editing copy back)
	}
	if (bKeep)
	{
		Still->Keeps = new FTheaterStillKeeps();
		Still->Keeps->bBeside = true; // (its next proxy fills every section's buffers once more, and those are kept)
	}
	else
	{
		delete Still->Keeps; // (the proxy that stands holds what it draws from; the next one fills its own, as before)
		Still->Keeps = nullptr;
	}
}

bool UTheaterStillMesh::Turns(const UProceduralMeshComponent* Mesh)
{
	const UTheaterStillMesh* Still = Cast<UTheaterStillMesh>(Mesh);
	return Still && Still->bTurns;
}

void UTheaterStillMesh::ShowSection(UProceduralMeshComponent* Mesh, int32 Section, bool bShown)
{
	if (!Turns(Mesh))
	{
		Mesh->SetMeshSectionVisible(Section, bShown);
		return;
	}
	if (Section < 0 || Section >= Mesh->GetNumSections())
	{
		return;
	}
	Mesh->GetProcMeshSection(Section)->bSectionVisible = bShown; // (what its next proxy goes by)
	if (Mesh->SceneProxy)
	{
		FTheaterStillProxy* Proxy = static_cast<FTheaterStillProxy*>(Mesh->SceneProxy); // (a model that turns has no other)
		ENQUEUE_RENDER_COMMAND(TheaterStillShowSection)([Proxy, Section, bShown](FRHICommandListImmediate&)
		{
			Proxy->Show(Section, bShown);
		});
	}
}

bool UTheaterStillMesh::PaintAgain(UProceduralMeshComponent* Mesh, int32 Section, const TArray<FColor>& Inks)
{
	if (!Turns(Mesh))
	{
		return false;
	}
	FProcMeshSection* Its = Section >= 0 && Section < Mesh->GetNumSections() ? Mesh->GetProcMeshSection(Section) : nullptr;
	if (!Its || Its->ProcVertexBuffer.Num() != Inks.Num())
	{
		return true; // (as UpdateMeshSection: nothing is changed by a list of another length)
	}
	for (int32 Point = 0; Point < Inks.Num(); ++Point)
	{
		Its->ProcVertexBuffer[Point].Color = Inks[Point];
	}
	if (Mesh->SceneProxy)
	{
		FTheaterStillProxy* Proxy = static_cast<FTheaterStillProxy*>(Mesh->SceneProxy);
		ENQUEUE_RENDER_COMMAND(TheaterStillPaintAgain)([Proxy, Section, Inks](FRHICommandListImmediate& RHICmdList)
		{
			Proxy->Paint(RHICmdList, Section, Inks);
		});
	}
	return true;
}

void UTheaterStillMesh::CreateRenderState_Concurrent(FRegisterComponentContext* Context)
{
	// (tc.Speed.LeanStill.) Every change to a model comes by here at the frame's end, also for a model that is hidden
	// and gets no proxy. The model is put into the scene, if it is shown: its proxy fills buffers from what was newly
	// laid and gives the editing copy back. Then what is kept of sections that have gone or been laid again is let
	// go (a tile of ground put away and cleared holds nothing from now, and not from when it is next laid and shown),
	// and what still has an editing copy (the model is hidden, or its proxy comes later with others) is set aside in
	// the chip's form, so that a square of woods laid out of sight is as lean as one that has been seen.
	// (KeepBeside: nothing is set aside, the editing copy being there; what is kept of changed sections goes just the same.)
	Super::CreateRenderState_Concurrent(Context);
	if (Keeps && Keeps->bBeside)
	{
		Keeps->Tidy(*this);
	}
	else if (Keeps)
	{
		if (IsInGameThread() && TheaterSpeed::IsLogging())
		{
			THEATER_SPEED_SCOPE(StillModelPutAside);
			Keeps->PutAside(*this);
		}
		else
		{
			Keeps->PutAside(*this);
		}
	}
}

void UTheaterStillMesh::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	// (a model thrown away lets its kept buffers go at once, as its proxy's went at once before, and not when the
	// engine next clears out)
	delete Keeps;
	Keeps = nullptr;
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void UTheaterStillMesh::BeginDestroy()
{
	delete Keeps;
	Keeps = nullptr;
	Super::BeginDestroy();
}

namespace
{
	/** What is kept of Mesh's section Its, where Mesh is a still mesh that has given that section's editing copy back. */
	const FTheaterStillKeeps::FKept* KeptOf(UProceduralMeshComponent* Mesh, int32 Section, const FProcMeshSection& Its)
	{
		const UTheaterStillMesh* Still = Cast<UTheaterStillMesh>(Mesh);
		const FTheaterStillKeeps* Lean = Still ? Still->Keeps : nullptr;
		if (!Lean || static_cast<size_t>(Section) >= Lean->Sections.size() || !Lean->Sections[static_cast<size_t>(Section)].Is() || !GivenBack(Its))
		{
			return nullptr;
		}
		return &Lean->Sections[static_cast<size_t>(Section)];
	}
}

int32 UTheaterStillMesh::PointsOf(UProceduralMeshComponent* Mesh, int32 Section)
{
	const FProcMeshSection* Its = Mesh && Section >= 0 && Section < Mesh->GetNumSections() ? Mesh->GetProcMeshSection(Section) : nullptr;
	if (!Its)
	{
		return 0;
	}
	const FTheaterStillKeeps::FKept* Kept = KeptOf(Mesh, Section, *Its);
	return Kept ? Kept->Points : Its->ProcVertexBuffer.Num();
}

int32 UTheaterStillMesh::CornersOf(UProceduralMeshComponent* Mesh, int32 Section)
{
	const FProcMeshSection* Its = Mesh && Section >= 0 && Section < Mesh->GetNumSections() ? Mesh->GetProcMeshSection(Section) : nullptr;
	if (!Its)
	{
		return 0;
	}
	const FTheaterStillKeeps::FKept* Kept = KeptOf(Mesh, Section, *Its);
	return Kept ? Kept->Corners : Its->ProcIndexBuffer.Num();
}

int32 UTheaterStillMesh::OwedOf(UProceduralMeshComponent* Mesh)
{
	int32 Points = 0;
	int64 Resent = 0;
	const UTheaterStillMesh* Still = Cast<UTheaterStillMesh>(Mesh);
	// (tc.Speed.LeanStill: a model that is not in the scene has its standing buffers off the chip, and the drawing
	// thread sends them again when it is shown: tc.Speed.LeanStillResend)
	const bool bOffChip = Still && Still->Keeps && Still->SceneProxy == nullptr;
	for (int32 Section = 0; Mesh && Section < Mesh->GetNumSections(); ++Section)
	{
		const FProcMeshSection* Its = Mesh->GetProcMeshSection(Section);
		Points += Still && Still->Keeps ? Still->Keeps->Owed(*Mesh, Section) : Its ? Its->ProcVertexBuffer.Num() : 0;
		if (bOffChip && Its)
		{
			Resent += Still->Keeps->Stands(Section, *Its) ? Still->Keeps->Sections[static_cast<size_t>(Section)].Points : 0;
		}
	}
	if (Resent > 0)
	{
		const int32 Asked = CVarLeanStillResend.GetValueOnGameThread();
		const int64 Share = Asked < 0 ? 0 : Asked > 100 ? 100 : Asked;
		Points += static_cast<int32>((Resent * Share + 50) / 100);
	}
	return Points;
}

void UTheaterStillMesh::RemakeAll()
{
	for (TObjectIterator<UTheaterStillMesh> It; It; ++It)
	{
		if (It->IsRegistered())
		{
			It->MarkRenderStateDirty();
		}
	}
}
