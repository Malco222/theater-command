// The cloud test of tc.Speed.MapRuns in the still mesh itself (Campaign/TheaterStillMesh.cpp; waste, 26 December 2026):
// the game's own file, built on the stand-ins of Tools/lean_still/shim, plays the same life of the map's whole-map models
// four times over (the switch at 0, at 1, at 2, and turned between 1 and 2 as it plays) and must show the same in
// every picture of each.
//
// The models are the campaign map's: rivers with a section that is shown only low down and inks that change in place,
// their twin over the world's seam, the damp along them, frontiers that are laid again as they move, railways, works; and,
// beside them, one that throws a shadow, one that stands turned, one whose material moves its points, one of another
// kind and one too small to be cut. They are made and changed by the very calls CampaignMapActor.cpp makes, with the
// drawing thread now level with the game and now frames behind it.
//
// What is compared, for each camera of each picture: every triangle of which any part is in the picture, in the order it
// is drawn, read through to the chip's buffers: its three points' places, ways, texture places and inks, and the material
// it is drawn with; the points' places as the model stands. And on the game's side the whole editing copy. The stand-ins
// complain by themselves about a proxy taken for the engine's own, about a buffer written past its end or off the
// drawing thread, and about anything left over; the build runs under the address checker.
//
// What must hold besides: at 0 each model is made and drawn the way it was before (the rivers by the engine's own proxy,
// every other from its kept orders); at 2 everything is sent whole; at 1 a model that throws a shadow, stands turned, moves
// its points or is of another kind is sent whole, and of the others far less is sent.
//
// Usage: Tools/map_runs/run.sh [lives] [frames a life] (the test itself: also the number of its first life)

#include "Campaign/TheaterSpeed.h"
#include "Campaign/TheaterStillMesh.h"
#include "eye.h"

#include <cstdlib>

namespace
{
	int64 Wrong = 0;
	void Expect(bool bHolds, const char* What, long long A = 0, long long B = 0)
	{
		if (!bHolds && ++Wrong <= 20)
		{
			std::printf("WRONG: %s (%lld, %lld)\n", What, A, B);
		}
	}

	struct FDice
	{
		uint64 State;
		uint64 Next()
		{
			State ^= State << 13;
			State ^= State >> 7;
			State ^= State << 17;
			return State;
		}
		uint32 Roll(uint32 Sides) { return static_cast<uint32>((Next() >> 11) % Sides); }
		double Unit() { return static_cast<double>(Next() >> 11) / 9007199254740992.0; }
	};

	constexpr double North = 8000.0, East = 14000.0;
	enum EModel { Rivers, RiversTwin, Damp, Borders, Railways, Works, Shadowed, Turned, Moving, Other, Small, Models };
	const TCHAR* const Kinds[Models] = { "Rivers", "OverSeam", "RiverDamp", "Borders", "Railways", "Works", "Buildings", "Railways", "Works", "Body", "Borders" };
	const TCHAR* const Names[Models] = { "the rivers", "the rivers' twin", "the damp", "the frontiers", "the railways", "the works", "a model that throws a shadow", "a model that stands turned", "a model whose points move", "a model of another kind", "a small model" };
	bool Cut(int32 Model) { return Model <= Works; } // (those that the switch at 1 sends less of)

	/** What one playing told. */
	struct FTold
	{
		std::vector<uint64> Pictures; // each camera of each picture
		std::vector<uint64> Copies; // by the frame, on the game's side
		int64 Whole[Models] = {}, Sent[Models] = {}, InSight[Models] = {}, Afresh[Models] = {}, Draws[Models] = {}, Times[Models] = {};
	};

	struct FShape
	{
		TArray<FVector> Places, Normals;
		TArray<int32> Corners;
		TArray<FVector2D> Spots;
		TArray<FColor> Inks;
		TArray<FProcMeshTangent> Tangents;
	};
	/** Bands that wander over a part of the world, two triangles a step. */
	FShape Bands(FDice& Dice, int32 Triangles)
	{
		FShape To;
		const int32 Steps = 60;
		for (int32 Band = 0; To.Corners.Num() < Triangles * 3; ++Band)
		{
			double X = (Dice.Unit() - 0.5) * North, Y = (Dice.Unit() - 0.5) * East, Way = Dice.Unit() * 6.28;
			for (int32 At = 0; At <= Steps; ++At)
			{
				const int32 Point = To.Places.Num();
				const double Z = Dice.Unit() * 60.0;
				for (const double Side : { -3.0, 3.0 })
				{
					To.Places.Add(FVector{ X + std::sin(Way) * Side, Y - std::cos(Way) * Side, Z });
					To.Normals.Add(FVector{ 0.0, 0.0, 1.0 });
					To.Spots.Add(FVector2D{ At * 0.25, Side });
					FColor Ink;
					Ink.R = static_cast<uint8>(Dice.Roll(256));
					Ink.A = static_cast<uint8>(Dice.Roll(256));
					To.Inks.Add(Ink);
				}
				if (At > 0)
				{
					for (const int32 Corner : { Point - 2, Point, Point - 1, Point - 1, Point, Point + 1 })
					{
						To.Corners.Add(Corner);
					}
				}
				Way += (Dice.Unit() - 0.5) * 0.9;
				X += std::cos(Way) * 9.0;
				Y += std::sin(Way) * 9.0;
			}
		}
		return To;
	}
	void Lay(UProceduralMeshComponent* Mesh, int32 Section, const FShape& Its)
	{
		Mesh->CreateMeshSection(Section, Its.Places, Its.Corners, Its.Normals, Its.Spots, Its.Inks, Its.Tangents, false);
	}

	uint64 CopyOf(UProceduralMeshComponent* Mesh)
	{
		uint64 Sum = 0;
		for (int32 Section = 0; Section < Mesh->GetNumSections(); ++Section)
		{
			const FProcMeshSection* Its = Mesh->GetProcMeshSection(Section);
			for (const FProcMeshVertex& Point : Its->ProcVertexBuffer)
			{
				Sum = Stand::MixBytes(Sum, &Point.Position, sizeof(Point.Position));
				Sum = Stand::MixBytes(Sum, &Point.Normal, sizeof(Point.Normal));
				Sum = Stand::MixBytes(Sum, &Point.UV0, sizeof(Point.UV0));
				Sum = Stand::MixBytes(Sum, &Point.Color, sizeof(Point.Color));
			}
			Sum = Stand::MixBytes(Sum, Its->ProcIndexBuffer.GetData(), static_cast<size_t>(Its->ProcIndexBuffer.Num()) * 4);
			Sum = Stand::Mix(Sum, Its->bSectionVisible ? 1 : 2);
		}
		return Sum;
	}

	struct FCamera
	{
		MapEye::FEye Eye;
		FSceneView View;
	};
	FCamera CameraOver(double X, double Y, double Zoom, double Heading)
	{
		FCamera Out;
		Out.Eye = MapEye::Over(X, Y, Zoom, Heading);
		for (const MapEye::FEdge& Edge : Out.Eye.Edges)
		{
			Out.View.ViewFrustum.Planes.push_back(FPlane{ Edge.Way.X, Edge.Way.Y, Edge.Way.Z, Edge.Off });
		}
		Out.View.ViewMatrices.Eye = FVector{ Out.Eye.At.X, Out.Eye.At.Y, Out.Eye.At.Z };
		return Out;
	}

	/** On the drawing thread, when it comes to a frame: every camera's picture, read triangle by triangle. */
	void Read(FTold& Told, const std::vector<FCamera>& Cameras, bool bWire, const std::vector<int32>& ModelOf, int32 Mode)
	{
		std::vector<const FSceneView*> Views;
		for (const FCamera& Each : Cameras)
		{
			Views.push_back(&Each.View);
		}
		FSceneViewFamily Family;
		Family.EngineShowFlags.Wireframe = bWire;
		for (size_t Which = 0; Which < Cameras.size(); ++Which)
		{
			std::vector<std::pair<int32, uint64>> Sums;
			for (const Stand::FShown& Shown : Stand::DrawnIn(Views, Which, Family))
			{
				const int32 Serial = Shown.Proxy->OfSerial, Model = ModelOf[static_cast<size_t>(Serial)];
				const FMatrix& Stands = Shown.Proxy->GetLocalToWorld();
				uint64 Sum = 0;
				++Told.Times[Model];
				Told.Afresh[Model] += Shown.bAfresh ? 1 : 0;
				Told.Draws[Model] += static_cast<int64>(Shown.Orders.size());
				const FIndexBuffer* Last = nullptr;
				uint32 Past = 0;
				for (const Stand::FKeptOrder& Order : Shown.Orders)
				{
					const FStaticMeshDataType& Data = Order.Factory->Data;
					const TArray<uint32>& Corners = static_cast<const FDynamicMeshIndexBuffer32*>(Order.Corners)->Indices;
					const bool bHeld = Order.Factory->IsInitialized() && Data.Places->IsInitialized() && Data.Ways->IsInitialized() && Data.Inks->IsInitialized() && Order.Corners->IsInitialized();
					Stand::Check(bHeld, "a model drawn from buffers the chip does not hold");
					Stand::Check((Order.First + Order.Triangles * 3) <= static_cast<uint32>(Corners.Num()) && Order.First % 3 == 0 && Order.MaxPoint + 1 == Data.Places->GetNumVertices(), "a batch that runs past its model's list");
					Expect(Order.Corners != Last || Order.First > Past, "a model's batches that lie over one another or are out of order", Order.First, Past);
					Expect(Order.Corners == Last || !bHeld || Order.First == 0 || (Mode != 0 && Cut(Model)), "a model that is not to be cut is not drawn from its first triangle", Model);
					if (Order.Corners != Last)
					{
						Told.Whole[Model] += Corners.Num() / 3;
					}
					Last = Order.Corners;
					Past = Order.First + Order.Triangles * 3;
					Told.Sent[Model] += Order.Triangles;
					for (uint32 Corner = Order.First; bHeld && Corner < Past; Corner += 3)
					{
						MapEye::FSpot Spots[3];
						for (uint32 K = 0; K < 3; ++K)
						{
							const FVector3f& Place = Data.Places->Places[Corners.GetData()[Corner + K]];
							const FVector Here = Stands.TransformPosition(FVector{ Place.X, Place.Y, Place.Z });
							Spots[K] = { Here.X, Here.Y, Here.Z };
						}
						if (!MapEye::Touches(Cameras[Which].Eye, Spots[0], Spots[1], Spots[2]))
						{
							continue;
						}
						++Told.InSight[Model];
						Sum = Stand::MixBytes(Sum, Spots, sizeof(Spots));
						for (uint32 K = 0; K < 3; ++K)
						{
							const size_t Point = Corners.GetData()[Corner + K];
							Sum = Stand::MixBytes(Sum, &Data.Ways->Ways[Point * 2], sizeof(FPackedNormal) * 2);
							Sum = Stand::MixBytes(Sum, &Data.Spots->Spots[Point * Data.Spots->Each], sizeof(FVector2f) * Data.Spots->Each);
							Sum = Stand::MixBytes(Sum, &Data.Inks->Inks[Point], sizeof(FColor));
						}
						Sum = Stand::Mix(Sum, bWire ? 0u : static_cast<uint64>(Order.Ink->Of->Serial));
					}
				}
				Sums.emplace_back(Serial, Sum);
			}
			std::sort(Sums.begin(), Sums.end());
			uint64 All = 0;
			for (const std::pair<int32, uint64>& Each : Sums)
			{
				All = Stand::Mix(Stand::Mix(All, static_cast<uint64>(Each.first)), Each.second);
			}
			Told.Pictures.push_back(All);
		}
	}

	/** One life of the map. Mode: 0, 1, 2 the switch as it stands from the start; 3 turned between 1 and 2 as it plays. */
	FTold Play(uint64 Seed, int32 Mode, int32 Frames)
	{
		FTold Told;
		FDice Dice{ Seed * 0x9e3779b97f4a7c15ull + 1 };
		Stand::Made = 0;
		TheaterSpeed::bStillMeshes = TheaterSpeed::bStillShade = true;
		TheaterSpeed::bLogging = false;
		Stand::Set("tc.Speed.LeanStill", static_cast<int32>(Seed % 2));
		Stand::Set("tc.Speed.MapRuns", Mode == 3 ? 1 : Mode);

		UObject World;
		std::vector<UMaterialInterface*> Inks;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Inks.push_back(NewObject<UMaterialInterface>(&World, FName("Ink")));
		}
		Inks[3]->bMovesPoints = true;

		// The table laid, as BuildMap lays it.
		UProceduralMeshComponent* Mesh[Models] = {};
		std::vector<int32> ModelOf(64, -1);
		bool bBeyond = true;
		const auto New = [&World](int32 Model) -> UProceduralMeshComponent*
		{
			if (Model == Rivers || Model == RiversTwin)
			{
				// (MakeRiversTurn, LayOverSeam)
				UProceduralMeshComponent* Turning = UTheaterStillMesh::MakeTurning(&World, Kinds[Model]);
				return Turning ? Turning : NewObject<UProceduralMeshComponent>(&World, FName(Kinds[Model]));
			}
			return UTheaterStillMesh::Make(&World, Kinds[Model]);
		};
		for (int32 Model = 0; Model < Models; ++Model)
		{
			UProceduralMeshComponent* Its = Mesh[Model] = New(Model);
			Expect(UTheaterStillMesh::Turns(Its) == (Mode != 0 && (Model == Rivers || Model == RiversTwin)), "a model that turns where it should not, or does not where it should", Model);
			ModelOf[static_cast<size_t>(Its->Serial)] = Model;
			Its->SetCastShadow(Model == Shadowed);
			if (Model == RiversTwin)
			{
				Its->SetStands(FTranslationMatrix(FVector{ 0.0, East, 0.0 }));
			}
			if (Model == Turned)
			{
				FMatrix Round;
				Round.M[0][0] = Round.M[1][1] = 0.8;
				Round.M[0][1] = 0.6;
				Round.M[1][0] = -0.6;
				Its->SetStands(Round);
			}
			const FShape Shape = Bands(Dice, Model == Small ? 1000 : 2600);
			Lay(Its, 0, Shape);
			Its->SetMaterial(0, Inks[Model == Moving ? 3 : static_cast<size_t>(Model % 3)]);
			if (Model <= RiversTwin)
			{
				Lay(Its, 1, Bands(Dice, 3400));
				Its->SetMaterial(1, Inks[1]);
			}
			Its->RegisterComponent();
		}

		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Stand::bThrowAwayLate = Dice.Roll(2) == 0;
			const uint32 What = Dice.Roll(20), More = Dice.Roll(1000);
			const int32 Which = static_cast<int32>(Dice.Roll(Models));
			UProceduralMeshComponent* Its = Mesh[Which];
			if (What < 5)
			{
				// (UpdateFineSheets: the rivers beyond the main land only low down; KeepSeamTwins shows the twin's the same)
				bBeyond = !bBeyond;
				UTheaterStillMesh::ShowSection(Mesh[Rivers], 1, bBeyond);
				UTheaterStillMesh::ShowSection(Mesh[RiversTwin], 1, bBeyond);
			}
			else if (What < 9)
			{
				// (RecolourRivers)
				const int32 Section = static_cast<int32>(More % 2);
				const FProcMeshSection* Old = Mesh[Rivers]->GetProcMeshSection(Section);
				TArray<FColor> New_;
				for (const FProcMeshVertex& Point : Old->ProcVertexBuffer)
				{
					FColor Ink = Point.Color;
					Ink.G = static_cast<uint8>(Ink.G + More % 7);
					Ink.B = static_cast<uint8>(Dice.Roll(256));
					New_.Add(Ink);
				}
				if (More % 50 == 0)
				{
					New_.Add(FColor()); // (a list that does not fit is let be, by the engine's call and by ours)
				}
				if (!UTheaterStillMesh::PaintAgain(Mesh[Rivers], Section, New_))
				{
					TArray<FVector> Positions;
					for (const FProcMeshVertex& Point : Old->ProcVertexBuffer)
					{
						Positions.Add(Point.Position);
					}
					if (New_.Num() == Positions.Num())
					{
						Mesh[Rivers]->UpdateMeshSection(Section, Positions, TArray<FVector>(), TArray<FVector2D>(), New_, TArray<FProcMeshTangent>());
					}
				}
			}
			else if (What < 12 && Which != Small)
			{
				Lay(Its, 0, Bands(Dice, 2100 + static_cast<int32>(More))); // (a frontier has moved)
			}
			else if (What < 13)
			{
				Its->SetVisibility(!Its->IsVisible());
			}
			else if (What < 14 && Which != Moving)
			{
				Its->SetMaterial(0, Inks[More % 3]);
			}
			else if (What < 15)
			{
				Its->MarkRenderStateDirty();
			}
			else if (What < 16)
			{
				Mesh[RiversTwin]->SetStands(FTranslationMatrix(FVector{ 0.0, More % 2 == 0 ? East : -East, 0.0 }));
			}
			else if (What < 17)
			{
				TheaterSpeed::bStillShade = !TheaterSpeed::bStillShade;
				UTheaterStillMesh::RemakeAll();
			}
			else if (What < 18 && Which == Works)
			{
				// (taken off the table, thrown away, laid new)
				Its->DestroyComponent();
				Its = Mesh[Which] = New(Which);
				ModelOf.resize(static_cast<size_t>(std::max(Its->Serial + 1, static_cast<int32>(ModelOf.size()))), -1);
				ModelOf[static_cast<size_t>(Its->Serial)] = Which;
				Its->SetCastShadow(false);
				Lay(Its, 0, Bands(Dice, 2600));
				Its->RegisterComponent();
			}

			// The frame's end: what has changed gets its render state anew.
			const std::vector<UObject*> Now = Stand::Objects;
			const Stand::EThread Where = Dice.Roll(3) == 0 ? Stand::Worker : Stand::Game;
			for (UObject* Each : Now)
			{
				UActorComponent* Part = dynamic_cast<UActorComponent*>(Each);
				if (Part && Part->bRegistered && Part->bRenderStateDirty)
				{
					Stand::Thread = Where;
					Part->RecreateRenderState_Concurrent();
					Stand::Thread = Stand::Game;
				}
			}
			uint64 Copy = 0;
			for (UProceduralMeshComponent* Each : Mesh)
			{
				Copy = Stand::Mix(Copy, CopyOf(Each));
			}
			Told.Copies.push_back(Copy);

			// The picture is sent, with one or two cameras over the land.
			std::vector<FCamera> Cameras;
			const uint32 Count = 1 + Dice.Roll(2);
			for (uint32 Each = 0; Each < Count; ++Each)
			{
				const double X = (Dice.Unit() - 0.5) * North, Y = (Dice.Unit() - 0.5) * East * 1.6, Zoom = Dice.Unit();
				Cameras.push_back(CameraOver(X, Y, Zoom, Dice.Roll(3) == 0 ? Dice.Unit() * 6.28 : 0.0));
			}
			const bool bWire = Dice.Roll(25) == 0;
			const int32 Turn = Mode == 3 ? static_cast<int32>(1 + Dice.Roll(2)) : (Dice.Roll(2), Mode);
			FTold* To = &Told;
			Stand::Enqueue([To, Cameras, bWire, ModelOf, Turn](FRHICommandListImmediate&)
			{
				if (Turn != 0)
				{
					Stand::Set("tc.Speed.MapRuns", Turn);
				}
				Stand::SceneUpdate();
				Read(*To, Cameras, bWire, ModelOf, Turn);
			});
			const uint32 Pace = Dice.Roll(4);
			Stand::Pump(Pace < 2 ? SIZE_MAX : Pace == 2 ? 0 : Dice.Roll(12));
		}

		for (UProceduralMeshComponent* Each : Mesh)
		{
			Each->DestroyComponent();
		}
		Stand::Enqueue([](FRHICommandListImmediate&) { Stand::SceneUpdate(); });
		Stand::Pump(SIZE_MAX);
		for (UObject* Each : Stand::Objects)
		{
			Each->BeginDestroy();
			delete Each;
		}
		Stand::Objects.clear();
		Stand::Pump(SIZE_MAX);
		Expect(Stand::Orders.empty() && Stand::Coming.empty() && Stand::Going.empty() && Stand::Scene.empty() && Stand::Proxies == 0 && Stand::Resources == 0 && Stand::Factories == 0 && Stand::ChipBytes == 0,
			"something left over at the end", Stand::Proxies, Stand::Resources);
		return Told;
	}

	void Compare(const FTold& Off, const FTold& On, const char* Which, uint64 Seed)
	{
		Expect(Off.Pictures.size() == On.Pictures.size() && Off.Copies == On.Copies, "another number of pictures, or another editing copy", static_cast<long long>(Seed));
		for (size_t At = 0; At < Off.Pictures.size() && At < On.Pictures.size(); ++At)
		{
			if (Off.Pictures[At] != On.Pictures[At])
			{
				Expect(false, Which, static_cast<long long>(Seed), static_cast<long long>(At));
				break;
			}
		}
		for (int32 Model = 0; Model < Models; ++Model)
		{
			Expect(Off.InSight[Model] == On.InSight[Model] && Off.Times[Model] == On.Times[Model], Names[Model], Off.InSight[Model], On.InSight[Model]);
		}
	}
}

int main(int ArgC, char** ArgV)
{
	const int32 Lives = ArgC > 1 ? std::atoi(ArgV[1]) : 12, Frames = ArgC > 2 ? std::atoi(ArgV[2]) : 60, First = ArgC > 3 ? std::atoi(ArgV[3]) : 1;
	FTold Sum[4];
	int64 Pictures = 0;
	for (int32 Life = First; Life < First + Lives; ++Life)
	{
		const uint64 Seed = static_cast<uint64>(Life);
		FTold Told[4];
		for (int32 Mode = 0; Mode < 4; ++Mode)
		{
			Told[Mode] = Play(Seed, Mode, Frames);
			for (int32 Model = 0; Model < Models; ++Model)
			{
				Sum[Mode].Whole[Model] += Told[Mode].Whole[Model];
				Sum[Mode].Sent[Model] += Told[Mode].Sent[Model];
				Sum[Mode].InSight[Model] += Told[Mode].InSight[Model];
				Sum[Mode].Afresh[Model] += Told[Mode].Afresh[Model];
				Sum[Mode].Draws[Model] += Told[Mode].Draws[Model];
				Sum[Mode].Times[Model] += Told[Mode].Times[Model];
			}
		}
		Pictures += static_cast<int64>(Told[0].Pictures.size());
		Compare(Told[0], Told[1], "with the switch at 1 another PICTURE than at 0", Seed);
		Compare(Told[0], Told[2], "with the switch at 2 another PICTURE than at 0", Seed);
		Compare(Told[0], Told[3], "with the switch TURNED as it plays another PICTURE than at 0", Seed);
	}
	std::printf("%d lives of %d frames, %lld pictures, each at 0, 1, 2 and turned between 1 and 2\n", Lives, Frames, static_cast<long long>(Pictures));
	std::printf("  of a hundred triangles (at 0, at 1, at 2; truly in the picture), and the draws a picture at 1:\n");
	for (int32 Model = 0; Model < Models; ++Model)
	{
		const auto Share = [&Sum, Model](int32 Mode) { return 100.0 * static_cast<double>(Sum[Mode].Sent[Model]) / static_cast<double>(std::max<int64>(1, Sum[0].Whole[Model])); };
		std::printf("  %-30s %6.1f %6.1f %6.1f  %5.1f  %5.1f draws\n", Names[Model], Share(0), Share(1), Share(2), 100.0 * static_cast<double>(Sum[0].InSight[Model]) / static_cast<double>(std::max<int64>(1, Sum[0].Whole[Model])),
			static_cast<double>(Sum[1].Draws[Model]) / static_cast<double>(std::max<int64>(1, Sum[1].Times[Model])));
		Expect(Sum[0].InSight[Model] > 0 && Sum[0].Sent[Model] == Sum[0].Whole[Model] && Sum[2].Sent[Model] == Sum[0].Whole[Model], "at 0 or at 2 a model is not sent whole", Sum[0].Sent[Model], Sum[2].Sent[Model]);
		Expect(Cut(Model) ? 2 * Sum[1].Sent[Model] < Sum[0].Sent[Model] : Sum[1].Sent[Model] == Sum[0].Sent[Model], Cut(Model) ? "at 1 a model is sent nearly whole" : "at 1 a model that is not to be cut is not sent whole", Model);
		// (afresh every frame: the engine's own proxy at 0, and ours for the rivers; the others only at 1)
		const bool bTurning = Model == Rivers || Model == RiversTwin, bAfresh = Cut(Model) || Model == Turned || Model == Small;
		Expect(Sum[0].Afresh[Model] == (bTurning ? Sum[0].Times[Model] : 0) && Sum[2].Afresh[Model] == Sum[0].Afresh[Model], "another way of drawing at 0 or at 2", Model, Sum[0].Afresh[Model]);
		Expect(Sum[1].Afresh[Model] == (bAfresh ? Sum[1].Times[Model] : 0), "another way of drawing at 1", Model, Sum[1].Afresh[Model]);
	}
	for (const std::string& Line : Stand::Said)
	{
		std::printf("  the log: %s\n", Line.c_str());
	}
	if (Wrong != 0 || Stand::Faults != 0)
	{
		std::printf("FAILED: %lld wrong, %lld faults\n", static_cast<long long>(Wrong), static_cast<long long>(Stand::Faults));
		return 1;
	}
	std::printf("PASS: the same triangles in every picture, in the same order, whatever the switch\n");
	return 0;
}
