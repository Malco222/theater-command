// The sea battle's foam sent the lean way (tc.Speed.LeanFoam, 26 December 2026), its cloud test. The game's own DrawMarks,
// LayFoam, LayFoamLean and SendFoam (cut out of Battle/SeaBattle.cpp by lean_cut.py), its Battle/SeaFoam.cpp and its
// Battle/SeaFoamMesh.cpp play a recorded battle on stand-ins of the engine (shim/engine.h). At every moment that is drawn the foam goes
// to four meshes: through the procedural mesh as before (0), straight to the chip's buffers (1), so and worked out over the cores (2),
// and to one whose switch is turned while the battle stands. A drawing thread some frames behind then reads what each mesh
// draws out of the chip's buffers, through what its proxy hands over, and holds the three to the first:
//   - the same triangles in the same order, and of each corner its place, colour, normal, tangent and four texture places, to the bit;
//   - the same ink and the same bounds;
//   - so in the very picture after a cut too, from 3 m over the water (ships stand behind one another there, so their order shows),
//     from 20, 130 and 1,300 m, with oil on the water and without;
//   - no frame written to while the drawing thread may still read it, and nothing left on the chip at the end.
// Usage: lean_foam_test recording.json [from=SECONDS] [till=SECONDS]   (built by run.sh)

#define LEAN_FOAM_TEST
#include "engine.h"

#include "Battle/SeaFoamMesh.h"

#define main scene_main
#include "../fleet_sea/scene_test.cpp"
#undef main

namespace
{
	/** One corner as the chip has it. */
	struct FCorner
	{
		const unsigned char *Place, *Colour, *Ways, *Spots;
		static constexpr size_t PlaceBytes = sizeof(FVector3f), ColourBytes = sizeof(FColor), WaysBytes = 2 * sizeof(FPackedNormal), SpotsBytes = 4 * sizeof(FVector2DHalf);
		bool operator==(const FCorner& C) const
		{
			return std::memcmp(Place, C.Place, PlaceBytes) == 0 && std::memcmp(Colour, C.Colour, ColourBytes) == 0 && std::memcmp(Ways, C.Ways, WaysBytes) == 0 && std::memcmp(Spots, C.Spots, SpotsBytes) == 0;
		}
	};
	/** What a mesh draws now, read on the drawing thread. */
	struct FPicture
	{
		explicit FPicture(const UProceduralMeshComponent& Mesh)
		{
			if (!Mesh.Shown)
			{
				return;
			}
			TArray<const FSceneView*> Views;
			static const FSceneView One;
			Views.Add(&One);
			Mesh.Shown->GetDynamicMeshElements(Views, FSceneViewFamily(), 1u, Collector);
			Stand::Check(Collector.Added.size() <= 1, "a mesh of one section that hands over two pieces");
			if (Collector.Added.empty())
			{
				return;
			}
			const FMeshBatch& Batch = *Collector.Added[0];
			const FMeshBatchElement& Element = Batch.Elements[0];
			From = Batch.VertexFactory->From;
			Stand::Check(Batch.VertexFactory->IsHeld() && Element.IndexBuffer->IsHeld() && From && From->PositionVertexBuffer.IsHeld(), "drawn from a buffer that the chip does not hold");
			Stand::Check(!Batch.bCanApplyViewModeOverrides && !Batch.bWireframe && !Batch.ReverseCulling && Batch.Type == PT_TriangleList, "drawn otherwise than the procedural mesh");
			Index = reinterpret_cast<const uint32*>(Element.IndexBuffer->OnTheChip.Held.data()) + Element.FirstIndex;
			Corners = static_cast<size_t>(Element.NumPrimitives) * 3;
			Stand::Check((Element.FirstIndex + Corners) * sizeof(uint32) <= Element.IndexBuffer->OnTheChip.Held.size(), "drawn past the end of the triangles");
			Last = Element.MaxVertexIndex;
			Stand::Check((static_cast<size_t>(Last) + 1) * sizeof(FVector3f) <= From->PositionVertexBuffer.OnTheChip.Held.size(), "drawn past the end of the points");
			Ink = Batch.MaterialRenderProxy->Of;
		}
		FCorner At(size_t K) const
		{
			const size_t Point = std::min(Index[K], Last);
			Stand::Check(Index[K] <= Last, "a triangle's corner past the last point told");
			return FCorner{ From->PositionVertexBuffer.OnTheChip.Held.data() + Point * FCorner::PlaceBytes, From->ColorVertexBuffer.OnTheChip.Held.data() + Point * FCorner::ColourBytes,
				From->StaticMeshVertexBuffer.Ways.Held.data() + Point * FCorner::WaysBytes, From->StaticMeshVertexBuffer.TexCoordVertexBuffer.OnTheChip.Held.data() + Point * FCorner::SpotsBytes };
		}
		FMeshElementCollector Collector;
		const FStaticMeshVertexBuffers* From = nullptr;
		const uint32* Index = nullptr;
		size_t Corners = 0;
		uint32 Last = 0;
		const UMaterialInterface* Ink = nullptr;
	};

	/** One mesh, and what the scene keeps for it from picture to picture. */
	struct FWay
	{
		const char* Name;
		USeaFoamMesh Mesh;
		SeaFoam::Pieces Pieces;
		FSeaFoamCorners Corners;
		std::vector<SeaFoam::Net> Nets;
		TArray<int32> Rest;
		double Took = 0.0;
		long long Sent = 0, Listed = 0; // (pictures sent the lean way, and how many of them had another list of triangles)
		void Swap(ASeaBattle& G)
		{
			std::swap(G.FoamPieces, Pieces);
			std::swap(G.FoamCorners, Corners);
			std::swap(G.FoamNets, Nets);
			std::swap(G.FoamRest, Rest);
		}
	};
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::printf("lean_foam_test recording.json [from=SECONDS] [till=SECONDS]\n");
		return 2;
	}
	double From = -1.0e9, Till = 1.0e9;
	for (int K = 2; K < Argc; ++K)
	{
		const std::string Word = Argv[K];
		if (Word.rfind("from=", 0) == 0) From = std::atof(Word.c_str() + 5);
		if (Word.rfind("till=", 0) == 0) Till = std::atof(Word.c_str() + 5);
	}
	std::ifstream In(Argv[1], std::ios::binary);
	std::stringstream Text;
	Text << In.rdbuf();
	SeaFeed::Recording Rec;
	std::string Error;
	if (!SeaFeed::ReadRecording(Text.str(), Rec, Error) || Rec.Views.empty())
	{
		std::printf("cannot read %s: %s\n", Argv[1], Error.c_str());
		return 1;
	}
	std::printf("%s\n", Argv[1]);
	ASeaBattle G;
	G.State = std::make_shared<FSeaBattleState>(Rec.Seed ? Rec.Seed : 239);
	AAirStage Stage;
	G.Stage = &Stage;
	UMaterialInstanceDynamic FoamInk;
	G.FoamInk = &FoamInk;
	G.State->EndT = Rec.Views.back().Head.T;
	SeaShow::Show& Show = G.State->Show;
	Show.SetField(Rec.Board);
	Show.SetMine(SeaFeed::SideOf(Rec.Views.front().Head.Me));
	size_t Taken = 0;
	auto TakeNext = [&]()
	{
		const SeaFeed::Frame& F = Rec.Views[Taken++];
		Show.Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact);
	};
	TakeNext();

	// (the first the way it was, the next two the lean ways, the last turned from one to the other as the battle goes)
	std::vector<std::unique_ptr<FWay>> Ways;
	for (const char* Name : { "0", "1", "2", "turned" })
	{
		Ways.push_back(std::make_unique<FWay>());
		Ways.back()->Name = Name;
	}
	Rule Same{ "every triangle's corners are those of the foam sent as before, to the bit and in the same order" }, Many{ "as many triangles as before" }, Bounds{ "the same bounds" }, Inked{ "the same ink" },
		Up{ "every point of the foam faces straight up, as the lean mesh has it" }, Cut{ "whole in the very picture after a cut" };
	long long Pictures = 0, Triangles = 0, MostPoints = 0, Cuts = 0, LeanCuts = 0, Behind = 0, MostBehind = 0, OilPictures = 0, RestPictures = 0, Close = 0, CloseListed = 0, Turns = 0, Able = 0;
	uint64 Dice = 1234567;
	auto Roll = [&Dice](int Of)
	{
		Dice = Dice * 6364136223846793005ull + 1442695040888963407ull;
		return static_cast<int>((Dice >> 33) % static_cast<uint64>(Of));
	};
	const double BeginT = Rec.Views.front().Head.T, EndT = std::min(Till, Rec.Views.back().Head.T);
	int Turned = 0;
	bool bWasDrawn = false;
	for (int Fr = 0; BeginT + Fr / 30.0 <= EndT; ++Fr)
	{
		const double T = BeginT + Fr / 30.0;
		while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
		// (a cut every nine seconds: to the next ship, and from the next height)
		static const double Highs[4] = { 3.0, 20.0, 130.0, 1300.0 };
		const int View = Fr / 270;
		const bool bCut = Fr % 270 == 0;
		SeaShow::Vec Eye(0.0, -3000.0, 900.0), At(0.0, 0.0, 0.0);
		if (!Show.Ships().empty())
		{
			const SeaShow::ShipOut& By = Show.Ships()[static_cast<size_t>(View) % Show.Ships().size()];
			const double High = Highs[View % 4], Off = High < 10.0 ? 0.0 : 60.0 + High;
			const FVector2D Bow = SeaParts::Ahead(By.Heading);
			// (from 3 m: off her bow and looking back along her; the others from beside and behind)
			Eye = High < 10.0 ? SeaShow::Vec(By.At.X + Bow.X * (0.5 * By.Long + 40.0) + 12.0 * Bow.Y, By.At.Y + Bow.Y * (0.5 * By.Long + 40.0) - 12.0 * Bow.X, High) : SeaShow::Vec(By.At.X + 180.0 + Off, By.At.Y + Off, High);
			At = SeaShow::Vec(By.At.X, By.At.Y, 0.0);
		}
		G.EyeAt = G.World(Eye.X, Eye.Y, Eye.Z);
		const FVector Ahead = G.World(At.X, At.Y, At.Z) - G.EyeAt;
		G.EyeFacing.Ahead = Ahead * (1.0 / std::sqrt(Ahead.X * Ahead.X + Ahead.Y * Ahead.Y + Ahead.Z * Ahead.Z));
		Show.Eye = Eye;
		Show.Advance(T);
		G.State->BattleT = T;
		G.RealT = T;
		G.LayWakes();
		for (const SeaShow::Fx& E : Show.Effects)
		{
			if (E.Kind == SeaShow::FxKind::TrackStart)
			{
				ASeaBattle::FTrackLine& Line = G.Tracks.FindOrAdd(E.Key);
				Line.From = Line.Head = FVector2D(E.At.X, E.At.Y);
				Line.StopT = -1.0;
			}
			else if (E.Kind == SeaShow::FxKind::TrackMove || E.Kind == SeaShow::FxKind::TrackStop)
			{
				if (ASeaBattle::FTrackLine* Line = G.Tracks.Find(E.Key))
				{
					Line->Head = FVector2D(E.At.X, E.At.Y);
					if (E.Kind == SeaShow::FxKind::TrackStop) Line->StopT = T;
				}
			}
		}
		Show.Effects.clear();
		for (const SeaShow::ShipOut& Ship : Show.Ships())
		{
			if (Ship.Doing != SeaShow::Fate::Sinking || G.Breaks.Contains(Ship.Key) || Ship.How != "break") continue;
			ASeaBattle::FBreakUp& Made = G.Breaks.Add(Ship.Key);
			Made.At = FVector2D(Ship.At.X, Ship.At.Y);
			Made.T = T;
			Made.Heading = Ship.Heading;
			Made.Long = Ship.Long;
			Made.Beam = Ship.Beam;
		}
		// Drawn twice a second, at every cut, and every twelve seconds eight pictures running.
		const bool bDrawn = T >= From && (Fr % 15 == 0 || Fr % 360 < 8);
		if (!bDrawn)
		{
			G.SeeMenLand();
			bWasDrawn = false;
			continue;
		}
		G.bSeaOil = (Fr / 900) % 3 != 2;
		OilPictures += G.bSeaOil ? 1 : 0;
		const int Was = Turned;
		Turned = Roll(5) == 0 ? Roll(3) : Turned;
		Turns += Turned != Was ? 1 : 0;
		for (size_t W = 0; W < Ways.size(); ++W)
		{
			FWay& Way = *Ways[W];
			TheaterSpeed::Lean = W < 3 ? static_cast<int32>(W) : Turned;
			G.Foam = &Way.Mesh;
			Way.Swap(G);
			const TArray<int32>* const Before = G.FoamCorners.get();
			Able += W == 1 && Way.Mesh.Takes() ? 1 : 0; // (the first foam goes as before: its ink hangs on the section that makes)
			const auto Start = std::chrono::steady_clock::now();
			G.DrawMarks();
			Way.Took += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
			if (G.bFoamLean)
			{
				++Way.Sent;
				Way.Listed += G.FoamCorners.get() != Before ? 1 : 0;
				if (W == 1 && bWasDrawn && !bCut)
				{
					++Close;
					CloseListed += G.FoamCorners.get() != Before ? 1 : 0;
				}
				LeanCuts += W == 1 && bCut ? 1 : 0;
				RestPictures += W == 1 && G.FoamRest.Num() > 0 ? 1 : 0;
				MostPoints = std::max(MostPoints, static_cast<long long>(G.FoamPieces.First(G.FoamPieces.Count())));
			}
			Way.Swap(G);
			Way.Mesh.EndOfFrame();
		}
		G.Foam = nullptr;
		Cuts += bCut ? 1 : 0;
		bWasDrawn = true;
		Stand::Enqueue([&, T, bCut](FRHICommandListImmediate&)
		{
			const FPicture Old(Ways[0]->Mesh);
			++Pictures;
			Triangles += static_cast<long long>(Old.Corners / 3);
			for (size_t W = 1; W < Ways.size(); ++W)
			{
				const FPicture New(Ways[W]->Mesh);
				bool bSame = New.Corners == Old.Corners;
				Many.Ask(bSame, T, static_cast<int>(W));
				for (size_t K = 0; bSame && K < Old.Corners; ++K)
				{
					bSame = New.At(K) == Old.At(K);
				}
				Same.Ask(bSame, T, static_cast<int>(W));
				if (bCut) Cut.Ask(bSame, T, static_cast<int>(W));
				Inked.Ask(New.Corners == 0 || New.Ink == Old.Ink, T, static_cast<int>(W));
				Bounds.Ask(Ways[W]->Mesh.ShownBounds == Ways[0]->Mesh.ShownBounds, T, static_cast<int>(W));
			}
		});
		if (!Ways[0]->Mesh.ProcMeshSections.empty())
		{
			bool bUp = true;
			for (const FProcMeshVertex& Point : Ways[0]->Mesh.ProcMeshSections[0].ProcVertexBuffer) bUp = bUp && Point.Normal == FVector::UpVector && Point.Tangent == FProcMeshTangent();
			Up.Ask(bUp, T, 0);
		}
		// (the drawing thread is up to three pictures behind)
		Stand::Pump(static_cast<size_t>(Roll(4) * 14));
		Behind += Stand::Orders.empty() ? 0 : 1;
		MostBehind = std::max(MostBehind, static_cast<long long>(Stand::Orders.size()));
	}
	for (const std::unique_ptr<FWay>& Way : Ways) Way->Mesh.Leave();
	Stand::Pump(0);

	for (const Rule* Each : { &Same, &Many, &Cut, &Bounds, &Inked, &Up })
	{
		Check(Each->What, Each->Broke == 0 && Each->Held > 0, std::to_string(Each->Broke) + " of " + std::to_string(Each->Held) + (Each->Broke > 0 ? " not, first " + Each->First : " not"));
	}
	Check("no fault of a buffer, a frame or a thread", Stand::Faults == 0, std::to_string(Stand::Faults.load()));
	Check("nothing left on the chip", Stand::Held == 0, std::to_string(Stand::Held));
	Check("the lean way was the one played", Able > 0 && Ways[1]->Sent == Able && Ways[2]->Sent == Able && Ways[0]->Sent == 0 && FStandCores::Get().Elsewhere > 0,
		std::to_string(Ways[1]->Sent) + ", " + std::to_string(Ways[2]->Sent) + " and " + std::to_string(Ways[3]->Sent) + " of " + std::to_string(Pictures) + " pictures; " + std::to_string(FStandCores::Get().Elsewhere.load()) + " jobs on other cores");
	Check("a new proxy only where one is needed", Ways[1]->Mesh.Proxies <= 12 && Ways[2]->Mesh.Proxies <= 12, std::to_string(Ways[1]->Mesh.Proxies) + " and " + std::to_string(Ways[2]->Mesh.Proxies) + " (as before: " + std::to_string(Ways[0]->Mesh.Proxies) + "; turned " + std::to_string(Turns) + " times: " + std::to_string(Ways[3]->Mesh.Proxies) + ")");
	std::printf("  note  %lld pictures, %lld triangles, %lld points of ships' foam at the most; %lld cuts, %lld with oil, %lld with foam of DrawMarks' own; the drawing thread behind at %lld (%lld orders at the most)\n", Pictures, Triangles, MostPoints, Cuts, OilPictures, RestPictures, Behind, MostBehind);
	std::printf("  note  another list of triangles in %lld of %lld pictures, and in %lld of the %lld that came a thirtieth of a second after the last\n", Ways[1]->Listed, Ways[1]->Sent, CloseListed, Close);
	std::printf("  note  DrawMarks on one of this machine's cores, without the engine's own work: %.2f ms as before, %.2f lean, %.2f over the cores\n", Ways[0]->Took / static_cast<double>(Pictures), Ways[1]->Took / static_cast<double>(Pictures), Ways[2]->Took / static_cast<double>(Pictures));
	std::printf("  %d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
