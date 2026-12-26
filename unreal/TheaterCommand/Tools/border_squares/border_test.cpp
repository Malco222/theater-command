// The cloud test of tc.Speed.BordersSquares (waste, 26 December 2026): the campaign map's own border functions and the
// keeper of their twin over the world's seam, cut out of the game's sources (cut.py), with the game's own still mesh, on
// the stand-ins of table.h and of Tools/lean_still/shim. Two plays, each the same war played several times over with the
// same dice and the switch set otherwise:
//
//   world:   the real chart of the whole world, 2,067 provinces, the lines laid a hundred times and more as provinces
//            fall one by one, a few together, a country at once. Switch at 0 and at 1. It tells how many points are
//            turned over at each laying, and how many draws and triangles a few places of the camera get.
//   rounds:  a part of Europe's chart as a small round world, so that much of it lies within sight of the seam, in small
//            squares, under the address checker. Besides provinces that fall: countries that go from dark to light, fine
//            ground that stands up and goes, ground laid at another height, another map with more or fewer provinces, the
//            lines hidden and shown, their twin given up and laid again, every model made again, the drawing thread
//            frames behind the game. Switch at 0, at 1, turned as it plays, and turned with the kept lines turned off and
//            on besides (tc.Speed.BordersKept, tc.Speed.KeptHeights); tc.Speed.MapRuns at 0 in one life, at 1 in the next.
//
// What is compared, picture by picture: of the lines and of their twin, every triangle that any part of is in the
// picture, read through to the chip's buffers: its points' places, ways, texture places and inks, and its material. Not
// the order within a kind of line, which nothing shows (one ink, one material), but that the kinds come in their order.
// And the lines' bounds, and in the end the chip's memory. The stand-ins complain by themselves about a buffer let go
// while it is drawn from, and about anything left over.
//
// Usage: Tools/border_squares/run.sh [layings on the world] [lives of the small round world] [frames a life]

#include "table.h"

#include "eye.h"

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
	double Now()
	{
		return FPlatformTime::Seconds() * 1000.0;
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
		int32 Roll(int32 Sides) { return static_cast<int32>((Next() >> 11) % static_cast<uint64>(Sides)); }
		double Unit() { return static_cast<double>(Next() >> 11) / 9007199254740992.0; }
	};

	// ---- the chart ----

	struct FChart
	{
		TArray<FCampaignRegion> Regions;
		double Width = 0.0, Height = 0.0, West = 0.0, East = 0.0;
	};
	FChart ReadChart(const char* Path)
	{
		FChart To;
		std::ifstream From(Path);
		int32 Count = 0;
		From >> Count >> To.Width >> To.Height >> To.West >> To.East;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FCampaignRegion& Region = To.Regions.AddDefaulted_GetRef();
			int32 Near = 0, Rings = 0;
			From >> Region.Id >> Region.Owner.Text >> Near;
			for (int32 Which = 0; Which < Near; ++Which)
			{
				int32 Neighbor = 0;
				From >> Neighbor;
				Region.Neighbors.Add(Neighbor);
			}
			From >> Rings;
			for (int32 Which = 0; Which < Rings; ++Which)
			{
				int32 Points = 0;
				From >> Points;
				TArray<FVector2D>& Ring = Region.Polygons.AddDefaulted_GetRef();
				for (int32 At = 0; At < Points; ++At)
				{
					FVector2D Point;
					From >> Point.X >> Point.Y;
					Ring.Add(Point);
					Region.Bounds += Point;
				}
			}
			Expect(Region.Id == Index, "a province that does not stand where its number says", Region.Id, Index);
		}
		Expect(static_cast<bool>(From) && Count > 0, "the chart cannot be read");
		return To;
	}

	// ---- what a playing told ----

	struct FTold
	{
		std::vector<uint64> Pictures;
		std::vector<int64> InSight;
		std::vector<FBox> Bounds;
		int64 ChipAtEnd = 0;
		int64 Layings = 0, Laid = 0, Turned = 0, Triangles = 0, Draws = 0, MostDraws = 0, WorstLaid = 0, WorstTurned = 0;
		double LayMs = 0.0, TwinMs = 0.0, HandMs = 0.0;
		std::vector<std::pair<int64, int64>> Seen; // draws and triangles sent, camera by camera, at the end
	};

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
	inline uint64 Stir(uint64 Sum, uint64 More)
	{
		Sum = (Sum ^ More) * 0x9e3779b97f4a7c15ull;
		return Sum ^ (Sum >> 29);
	}
	uint64 StirBytes(uint64 Sum, const void* From, size_t Bytes)
	{
		for (size_t At = 0; At < Bytes; At += 8)
		{
			uint64 Word = 0;
			std::memcpy(&Word, static_cast<const unsigned char*>(From) + At, std::min<size_t>(8, Bytes - At));
			Sum = Stir(Sum, Word);
		}
		return Sum;
	}

	/** On the drawing thread, when it comes to a frame: each camera's picture, read triangle by triangle, summed so that
	 * the order of the triangles does not matter. Without a camera: all of it. */
	void Read(FTold& Told, const std::vector<FCamera>& Cameras, int32 LinesSerial, const std::vector<int32>& InkRank, bool bOnlyCount)
	{
		std::vector<const FSceneView*> Views;
		for (const FCamera& Each : Cameras)
		{
			Views.push_back(&Each.View);
		}
		const FSceneViewFamily Family;
		for (size_t Which = 0; Which < Cameras.size(); ++Which)
		{
			uint64 Sums[2] = {};
			int64 InSight = 0, Draws = 0, Triangles = 0;
			for (const Stand::FShown& Shown : Stand::DrawnIn(Views, Which, Family))
			{
				const FMatrix& Place = Shown.Proxy->GetLocalToWorld();
				uint64& Sum = Sums[Shown.Proxy->OfSerial == LinesSerial ? 0 : 1];
				int32 Rank = 0;
				Draws += static_cast<int64>(Shown.Orders.size());
				for (const Stand::FKeptOrder& Order : Shown.Orders)
				{
					Triangles += Order.Triangles;
					if (bOnlyCount)
					{
						continue;
					}
					const FStaticMeshDataType& Data = Order.Factory->Data;
					const TArray<uint32>& Corners = static_cast<const FDynamicMeshIndexBuffer32*>(Order.Corners)->Indices;
					const bool bHeld = Order.Factory->IsInitialized() && Data.Places->IsInitialized() && Data.Ways->IsInitialized() && Data.Inks->IsInitialized() && Order.Corners->IsInitialized();
					Stand::Check(bHeld, "lines drawn from buffers the chip does not hold");
					Stand::Check(Data.PlacesMade == Data.Places->Made && Data.WaysMade == Data.Ways->Made && Data.SpotsMade == Data.Spots->Made && Data.InksMade == Data.Inks->Made, "lines drawn through a binding to buffers that the chip has since been sent anew");
					Stand::Check(Order.First + Order.Triangles * 3 <= static_cast<uint32>(Corners.Num()) && Order.First % 3 == 0 && Order.MaxPoint + 1 == Data.Places->GetNumVertices(), "a batch that runs past its section's list");
					const int32 Its = InkRank[static_cast<size_t>(Order.Ink->Of->Serial)];
					Expect(Its >= Rank, "the kinds of line are drawn in another order", Its, Rank);
					Rank = Its;
					for (uint32 Corner = Order.First; bHeld && Corner < Order.First + Order.Triangles * 3; Corner += 3)
					{
						MapEye::FSpot Spots[3];
						size_t Points[3];
						for (uint32 K = 0; K < 3; ++K)
						{
							Points[K] = Corners.GetData()[Corner + K];
							const FVector3f& At = Data.Places->Places[Points[K]];
							Spots[K] = { At.X + Place.M[3][0], At.Y + Place.M[3][1], At.Z + Place.M[3][2] };
						}
						if (!MapEye::Touches(Cameras[Which].Eye, Spots[0], Spots[1], Spots[2]))
						{
							continue;
						}
						++InSight;
						uint64 One = StirBytes(static_cast<uint64>(Its) + 1, Spots, sizeof(Spots));
						for (const size_t Point : Points)
						{
							One = StirBytes(One, &Data.Ways->Ways[Point * 2], sizeof(FPackedNormal) * 2);
							One = StirBytes(One, &Data.Spots->Spots[Point * Data.Spots->Each], sizeof(FVector2f) * Data.Spots->Each);
							One = StirBytes(One, &Data.Inks->Inks[Point], sizeof(FColor));
						}
						Sum += One;
					}
				}
			}
			if (bOnlyCount)
			{
				Told.Seen.emplace_back(Draws, Triangles);
				continue;
			}
			Told.Pictures.push_back(Stir(Stir(0, Sums[0]), Sums[1]));
			Told.InSight.push_back(InSight);
			Told.Draws += Draws;
			Told.MostDraws = std::max(Told.MostDraws, Draws);
			Told.Triangles += Triangles;
		}
	}

	// ---- the table ----

	struct FTable
	{
		ACampaignMapActor* Map = nullptr;
		std::vector<int32> InkRank;
		std::vector<std::string> Tags;

		explicit FTable(uint64 InkSeed, const FChart& Chart)
		{
			Stand::Made = 0;
			Map = NewObject<ACampaignMapActor>(nullptr, FName("Table"));
			Map->InkMaterial = NewObject<UMaterialInterface>(Map, FName("Ink"));
			Map->ProvinceInk = NewObject<UMaterialInterface>(Map, FName("Ink"));
			Map->ProvincePaleInk = NewObject<UMaterialInterface>(Map, FName("Ink"));
			InkRank = { 0, 0, 1, 2, 3 };
			// (every country's own colour, dark or light, but one that the game does not know)
			FDice Colours{ InkSeed * 77 + 1 };
			for (const FCampaignRegion& Region : Chart.Regions)
			{
				if (std::find(Tags.begin(), Tags.end(), Region.Owner.Text) == Tags.end())
				{
					Tags.push_back(Region.Owner.Text);
					if (Tags.size() != 3)
					{
						FCampaignNation& Nation = Map->Data.Nations[Region.Owner.Text];
						Nation.Color = FColor{ static_cast<uint8>(Colours.Roll(256)), static_cast<uint8>(Colours.Roll(200)), static_cast<uint8>(Colours.Roll(256)), 255 };
					}
				}
			}
			Map->BorderMesh = UTheaterStillMesh::Make(Map, TEXT("Borders"));
			Map->BorderMesh->SetCastShadow(false);
			Map->BorderMesh->RegisterComponent();
		}

		/** The frame's end: what has changed gets its render state anew. */
		void EndFrame(FTold& Told, Stand::EThread Where)
		{
			const int64 Before = Stand::PointsSent;
			const double From = Now();
			const std::vector<UObject*> All = Stand::Objects;
			for (UObject* Each : All)
			{
				UActorComponent* Part = dynamic_cast<UActorComponent*>(Each);
				if (Part && Part->bRegistered && Part->bRenderStateDirty)
				{
					Stand::Thread = Where;
					Part->RecreateRenderState_Concurrent();
					Stand::Thread = Stand::Game;
				}
			}
			Told.HandMs += Now() - From;
			Told.Turned += Stand::PointsSent - Before;
			Told.WorstTurned = std::max(Told.WorstTurned, Stand::PointsSent - Before);
		}

		void CleanUp()
		{
			for (UObject* Each : Stand::Objects)
			{
				if (UActorComponent* Part = dynamic_cast<UActorComponent*>(Each); Part && !Part->bGarbage)
				{
					Part->DestroyComponent();
				}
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
		}
	};

	/** A province beside another country's falls to it, and Along more behind it. */
	void Fall(FCampaignMapData& Data, FDice& Dice, int32 Along)
	{
		for (int32 Try = 0; Try < 400; ++Try)
		{
			FCampaignRegion& Region = Data.Regions[Dice.Roll(Data.Regions.Num())];
			if (Region.Neighbors.Num() == 0)
			{
				continue;
			}
			const int32 From = Region.Neighbors[Dice.Roll(Region.Neighbors.Num())];
			if (!Data.Regions.IsValidIndex(From) || Data.Regions[From].Owner == Region.Owner)
			{
				continue;
			}
			const FString Victor = Data.Regions[From].Owner, Beaten = Region.Owner;
			Region.Owner = Victor;
			int32 At = Region.Id;
			for (int32 More = 0; More < Along; ++More)
			{
				for (const int32 Next : TArray<int32>(Data.Regions[At].Neighbors))
				{
					if (Data.Regions.IsValidIndex(Next) && Data.Regions[Next].Owner == Beaten)
					{
						Data.Regions[Next].Owner = Victor;
						At = Next;
						break;
					}
				}
			}
			return;
		}
	}
	void Capitulate(FCampaignMapData& Data, FDice& Dice)
	{
		const FString Beaten = Data.Regions[Dice.Roll(Data.Regions.Num())].Owner, Victor = Data.Regions[Dice.Roll(Data.Regions.Num())].Owner;
		for (FCampaignRegion& Region : Data.Regions)
		{
			if (Region.Owner == Beaten)
			{
				Region.Owner = Victor;
			}
		}
	}

	/** The points in the sections as they were laid, on the game's side. */
	int64 PointsIn(UProceduralMeshComponent* Mesh)
	{
		int64 Points = 0;
		for (int32 Section = 0; Mesh && Section < Mesh->GetNumSections(); ++Section)
		{
			Points += Mesh->GetProcMeshSection(Section)->ProcVertexBuffer.Num();
		}
		return Points;
	}

	void Compare(const FTold& Off, const FTold& On, const char* Which, long long Life)
	{
		Expect(Off.Pictures.size() == On.Pictures.size() && Off.Bounds.size() == On.Bounds.size(), "another number of pictures", Life);
		for (size_t At = 0; At < Off.Pictures.size() && At < On.Pictures.size(); ++At)
		{
			if (Off.Pictures[At] != On.Pictures[At] || Off.InSight[At] != On.InSight[At])
			{
				Expect(false, Which, Life, static_cast<long long>(At));
				break;
			}
		}
		for (size_t At = 0; At < Off.Bounds.size() && At < On.Bounds.size(); ++At)
		{
			if (!(Off.Bounds[At].Min == On.Bounds[At].Min) || !(Off.Bounds[At].Max == On.Bounds[At].Max))
			{
				Expect(false, "the lines' bounds are others", Life, static_cast<long long>(At));
				break;
			}
		}
		Expect(Off.ChipAtEnd == On.ChipAtEnd, "the chip holds more or less in the end", Off.ChipAtEnd, On.ChipAtEnd);
	}

	// ---- the whole world ----

	FTold World(const FChart& Chart, int32 Squares, int32 Layings)
	{
		FTold Told;
		FTable Table(5, Chart);
		ACampaignMapActor& Map = *Table.Map;
		FCampaignMapData& Data = Map.Data;
		Data.Regions = Chart.Regions;
		Data.Width = Chart.Width;
		Data.Height = Chart.Height;
		Data.WorldWidth = 9256.14;
		Data.WorldMinX = -500.0;
		Data.bWorld = Data.bFar = true;
		Data.Charted = FBox2D(FVector2D{ Chart.West, 0.0 }, FVector2D{ Chart.East, 5096.0 });
		Data.Rule();
		Stand::Set("tc.Speed.BordersSquares", Squares);
		Stand::Set("tc.Speed.LeanStill", 0);
		Stand::Set("tc.Speed.MapRuns", 0);
		SeamSight = 1700.0;
		BorderSquareMost = 32768;
		Stand::Said.clear();

		const std::vector<FCamera> Whole(1);
		FDice Dice{ 20261226 };
		for (int32 Laying = 0; Laying <= Layings; ++Laying)
		{
			if (Laying > 0)
			{
				const int32 What = Dice.Roll(40);
				What == 0 ? Capitulate(Data, Dice) : Fall(Data, Dice, What < 6 ? 1 + Dice.Roll(5) : 0);
			}
			const double From = Now();
			Map.BuildBorders();
			const double Then = Now();
			Map.KeepSeamTwins();
			const double After = Now();
			FTold Hand;
			Table.EndFrame(Hand, Stand::Game);
			Told.Bounds.push_back(Map.BorderMesh->LocalBounds);
			if (Laying == 0)
			{
				Told.ChipAtEnd = PointsIn(Map.BorderMesh); // (the points of the first laying, for the page)
			}
			else
			{
				++Told.Layings;
				Told.LayMs += Then - From;
				Told.TwinMs += After - Then;
				Told.HandMs += Hand.HandMs;
				Told.Turned += Hand.Turned;
				Told.WorstTurned = std::max(Told.WorstTurned, Hand.Turned);
			}
			FTold* To = &Told;
			const int32 Lines = Map.BorderMesh->Serial;
			const std::vector<int32> Rank = Table.InkRank;
			Stand::Enqueue([To, &Whole, Lines, Rank](FRHICommandListImmediate&)
			{
				Stand::SceneUpdate();
				Read(*To, Whole, Lines, Rank, false);
			});
			Stand::Pump(SIZE_MAX);
			if (Wrong != 0)
			{
				break;
			}
		}
		// What a few places of the camera get, with everything in sight sent whole and with tc.Speed.MapRuns.
		std::vector<FCamera> Places;
		for (const double Zoom : { 1.0, 0.75, 0.5, 0.2 })
		{
			const FVector Middle = Map.MapToWorld(900.0, 760.0);
			Places.push_back(CameraOver(Middle.X, Middle.Y, Zoom, 0.0));
		}
		for (const int32 Runs : { 0, 1 })
		{
			Stand::Set("tc.Speed.MapRuns", Runs);
			UTheaterStillMesh::RemakeAll();
			FTold Hand;
			Table.EndFrame(Hand, Stand::Game);
			FTold* To = &Told;
			Stand::Enqueue([To, &Places](FRHICommandListImmediate&)
			{
				Stand::SceneUpdate();
				Read(*To, Places, 0, {}, true);
			});
			Stand::Pump(SIZE_MAX);
		}
		Told.WorstLaid = Told.ChipAtEnd;
		Told.ChipAtEnd = Stand::ChipBytes;
		Table.CleanUp();
		return Told;
	}

	// ---- a small round world ----

	enum EMode { AsToday, InSquares, Turned, TurnedAll, Modes };
	const char* const ModeNames[Modes] = { "", "with the switch at 1 another PICTURE than at 0", "with the switch TURNED as it plays another PICTURE than at 0", "with the switch and the kept lines TURNED as it plays another PICTURE than at 0" };

	void TakeProvinces(FCampaignMapData& Data, const FChart& Chart, int32 Count)
	{
		// (another map: the provinces that both have keep their holders)
		TArray<FCampaignRegion> Next;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Next.Add(Index < Data.Regions.Num() ? Data.Regions[Index] : Chart.Regions[Index]);
		}
		Data.Regions = Next;
		Data.Rule();
	}

	FTold Rounds(const FChart& Chart, uint64 Seed, int32 Mode, int32 Frames)
	{
		FTold Told;
		FDice Dice{ Seed * 0x9e3779b97f4a7c15ull + 1 }, Own{ Seed * 131 + static_cast<uint64>(Mode) };
		FTable Table(Seed, Chart);
		ACampaignMapActor& Map = *Table.Map;
		FCampaignMapData& Data = Map.Data;
		int32 Provinces = 90 + Dice.Roll(60);
		TakeProvinces(Data, Chart, Provinces);
		FBox2D All(ForceInit);
		for (const FCampaignRegion& Region : Data.Regions)
		{
			All += Region.Bounds.Min;
			All += Region.Bounds.Max;
		}
		Data.Width = Chart.Width;
		Data.Height = Chart.Height;
		Data.WorldWidth = (All.Max.X - All.Min.X) * 1.1;
		Data.WorldMinX = All.Min.X + (All.Max.X - All.Min.X) * 0.3; // (the turn that places are kept in begins in the middle of the land)
		Data.bWorld = Data.bFar = Seed % 5 != 0;
		Data.Charted = FBox2D(FVector2D{ All.Min.X - 5.0, 0.0 }, FVector2D{ All.Min.X - 5.0 + Data.WorldWidth, Chart.Height });
		SeamSight = Data.WorldWidth * 0.3;
		BorderSquareMost = Seed % 3 == 0 ? 600 : 2500;
		const int32 Runs = static_cast<int32>(Seed % 2);
		int32 Switch = Mode == InSquares ? 1 : 0;
		TheaterSpeed::bStillMeshes = TheaterSpeed::bStillShade = TheaterSpeed::bBordersKept = TheaterSpeed::bKeptHeights = true;
		Stand::Set("tc.Speed.BordersSquares", Switch);
		Stand::Set("tc.Speed.MapRuns", Runs);
		Stand::Set("tc.Speed.LeanStill", static_cast<int32>(Seed % 3));
		Stand::Set("tc.Far.OverSeam", 1);
		Stand::Said.clear();
		std::vector<FColor> Before;

		bool bAsked = true;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Stand::bThrowAwayLate = Dice.Roll(2) == 0;
			const int32 What = Dice.Roll(32);
			if (What < 12)
			{
				Fall(Data, Dice, What < 4 ? 1 + Dice.Roll(4) : 0);
				bAsked = true;
			}
			else if (What < 13)
			{
				Capitulate(Data, Dice);
				bAsked = true;
			}
			else if (What < 15)
			{
				// (a country's colour: from dark to light, or back, or none that matters)
				FCampaignNation& Nation = Data.Nations[Table.Tags[static_cast<size_t>(Dice.Roll(static_cast<int32>(Table.Tags.size())))]];
				Nation.Color = FColor{ static_cast<uint8>(Dice.Roll(256)), static_cast<uint8>(Dice.Roll(256)), static_cast<uint8>(Dice.Roll(256)), 255 };
				bAsked = true;
			}
			else if (What < 19)
			{
				// (a fine sheet stands up, or one goes: in the turn of the world that its place is kept in)
				if (Map.Sheets.size() < 4 && Dice.Roll(3) > 0)
				{
					const double X = Data.WorldMinX + Dice.Unit() * Data.WorldWidth * 0.9, Y = All.Min.Y + Dice.Unit() * (All.Max.Y - All.Min.Y);
					Map.Sheets.emplace_back(FBox2D(FVector2D{ X, Y }, FVector2D{ X + 40.0 + Dice.Unit() * 60.0, Y + 40.0 + Dice.Unit() * 60.0 }), 1.0 + Dice.Unit() * 3.0);
					Map.ForgetKeptPoints(Map.Sheets.back().first);
				}
				else if (!Map.Sheets.empty())
				{
					const FBox2D Gone = Map.Sheets.front().first;
					Map.Sheets.erase(Map.Sheets.begin());
					Map.ForgetKeptPoints(Gone);
				}
				bAsked = bAsked || Dice.Roll(4) > 0; // (or it is left until the lines are next laid)
			}
			else if (What < 20)
			{
				Map.VerticalScale = Dice.Roll(2) == 0 ? 1.0f : 1.4f;
				bAsked = true;
			}
			else if (What < 21)
			{
				Provinces = 90 + Dice.Roll(60);
				TakeProvinces(Data, Chart, Provinces);
				bAsked = true;
			}
			else if (What < 23)
			{
				Map.BorderMesh->SetVisibility(!Map.BorderMesh->IsVisible());
			}
			else if (What < 24)
			{
				Stand::Set("tc.Far.OverSeam", Dice.Roll(2));
			}
			else if (What < 26)
			{
				Map.BorderMesh->MarkRenderStateDirty();
			}
			else if (What < 27)
			{
				Dice.Roll(2) == 0 ? TheaterSpeed::bStillShade = !TheaterSpeed::bStillShade : TheaterSpeed::bStillMeshes = !TheaterSpeed::bStillMeshes;
				UTheaterStillMesh::RemakeAll();
			}
			if (Mode >= Turned && Own.Roll(4) == 0)
			{
				Switch = 1 - Switch;
				Stand::Set("tc.Speed.BordersSquares", Switch);
			}
			if (Mode == TurnedAll && Own.Roll(4) == 0)
			{
				(Own.Roll(2) == 0 ? TheaterSpeed::bBordersKept : TheaterSpeed::bKeptHeights) = Own.Roll(2) == 0;
			}
			if (bAsked && Dice.Roll(8) > 0)
			{
				Map.BuildBorders();
				bAsked = false;
				++Told.Layings;
			}
			// (now and then the keeper comes a frame late: the lines and their twin are then of two frames, in every playing alike)
			if (Dice.Roll(12) > 0)
			{
				Map.KeepSeamTwins();
			}
			Table.EndFrame(Told, Dice.Roll(3) == 0 ? Stand::Worker : Stand::Game);
			Told.Bounds.push_back(Map.BorderMesh->LocalBounds);

			std::vector<FCamera> Cameras;
			if (Dice.Roll(3) == 0)
			{
				Cameras.emplace_back(); // (all of it)
			}
			const FVector Middle = Map.MapToWorld(Data.Charted.Min.X + (Dice.Unit() * 1.6 - 0.3) * Data.WorldWidth, All.Min.Y + Dice.Unit() * (All.Max.Y - All.Min.Y));
			Cameras.push_back(CameraOver(Middle.X, Middle.Y, Dice.Unit() * 0.7, Dice.Roll(3) == 0 ? Dice.Unit() * 6.28 : 0.0));
			FTold* To = &Told;
			const int32 Lines = Map.BorderMesh->Serial;
			const std::vector<int32> Rank = Table.InkRank;
			Stand::Enqueue([To, Cameras, Lines, Rank](FRHICommandListImmediate&)
			{
				Stand::SceneUpdate();
				Read(*To, Cameras, Lines, Rank, false);
			});
			const int32 Pace = Dice.Roll(4);
			Stand::Pump(Pace < 2 ? SIZE_MAX : Pace == 2 ? 0 : static_cast<size_t>(Dice.Roll(12)));
		}
		// In the end the chip holds as much whichever way it was laid.
		TheaterSpeed::bStillMeshes = true;
		Map.BorderMesh->SetVisibility(true);
		Map.KeepSeamTwins();
		UTheaterStillMesh::RemakeAll();
		Table.EndFrame(Told, Stand::Game);
		Stand::Enqueue([](FRHICommandListImmediate&) { Stand::SceneUpdate(); });
		Stand::Pump(SIZE_MAX);
		Told.ChipAtEnd = Stand::ChipBytes;
		Table.CleanUp();
		return Told;
	}
}

int main(int ArgC, char** ArgV)
{
	if (ArgC < 4)
	{
		std::printf("border_test world <chart> <layings>, or border_test rounds <chart> <first life> <lives> <frames>\n");
		return 2;
	}
	const std::string Part = ArgV[1];
	const FChart Chart = ReadChart(ArgV[2]);
	if (Part == "world")
	{
		const int32 Layings = std::atoi(ArgV[3]);
		FTold Told[2];
		for (const int32 Squares : { 0, 1 })
		{
			Told[Squares] = World(Chart, Squares, Layings);
		}
		for (const std::string& Line : Stand::Said)
		{
			if (Line.find("squares of country") != std::string::npos)
			{
				std::printf("the log: %s\n", Line.c_str());
			}
		}
		Compare(Told[0], Told[1], "with the switch at 1 another PICTURE than at 0", 0);
		std::printf("the whole world, %d provinces, %lld points of lines, laid again %d times as provinces fell\n", Chart.Regions.Num(), static_cast<long long>(Told[0].WorstLaid), Layings);
		for (const int32 Squares : { 0, 1 })
		{
			const FTold& Its = Told[Squares];
			const double Each = 1.0 / static_cast<double>(std::max<int64>(1, Its.Layings));
			std::printf("  tc.Speed.BordersSquares %d: %8.0f points turned over a laying (the most %lld), %.1f draws; here, not on the Mac: laid %.1f ms, twin %.1f ms, handed over %.1f ms\n", Squares,
				static_cast<double>(Its.Turned) * Each, static_cast<long long>(Its.WorstTurned), static_cast<double>(Its.Draws) / static_cast<double>(Its.Pictures.size()), Its.LayMs * Each, Its.TwinMs * Each, Its.HandMs * Each);
		}
		std::printf("  draws and triangles sent, the eye over the middle of Europe at zoom 1.00, 0.75, 0.50, 0.20:\n");
		for (size_t Runs = 0; Runs < 2; ++Runs)
		{
			for (const int32 Squares : { 0, 1 })
			{
				std::printf("    tc.Speed.MapRuns %d, BordersSquares %d:", static_cast<int>(Runs), Squares);
				for (size_t At = 0; At < 4; ++At)
				{
					const std::pair<int64, int64>& Seen = Told[Squares].Seen[Runs * 4 + At];
					std::printf("  %3lld draws %7lld", static_cast<long long>(Seen.first), static_cast<long long>(Seen.second));
				}
				std::printf("\n");
			}
		}
		for (size_t At = 0; At < 4; ++At)
		{
			Expect(Told[1].Seen[4 + At].second < Told[0].Seen[4 + At].second + 20000, "tc.Speed.MapRuns no longer cuts the lines to the picture", Told[1].Seen[4 + At].second, Told[0].Seen[4 + At].second);
		}
		Expect(Told[1].Turned * 12 < Told[0].Turned, "with the switch at 1 most of the points are still turned over", Told[1].Turned, Told[0].Turned);
	}
	else
	{
		const int32 First = std::atoi(ArgV[3]), Lives = ArgC > 4 ? std::atoi(ArgV[4]) : 4, Frames = ArgC > 5 ? std::atoi(ArgV[5]) : 120;
		int64 Pictures = 0, InSight = 0, Turns[Modes] = {}, Layings = 0;
		for (int32 Life = First; Life < First + Lives; ++Life)
		{
			FTold Told[Modes];
			for (int32 Mode = 0; Mode < Modes; ++Mode)
			{
				Told[Mode] = Rounds(Chart, static_cast<uint64>(Life), Mode, Frames);
				Turns[Mode] += Told[Mode].Turned;
				if (Mode > 0)
				{
					Compare(Told[0], Told[Mode], ModeNames[Mode], Life);
				}
			}
			Pictures += static_cast<int64>(Told[0].Pictures.size());
			Layings += Told[0].Layings;
			for (const int64 Each : Told[0].InSight)
			{
				InSight += Each;
			}
		}
		std::printf("%d lives of %d frames on a small round world, %lld layings, %lld pictures, %lld triangles in sight; points turned over: %lld at 0, %lld at 1, %lld turned, %lld turned with the kept lines\n", Lives, Frames, static_cast<long long>(Layings),
			static_cast<long long>(Pictures), static_cast<long long>(InSight), static_cast<long long>(Turns[0]), static_cast<long long>(Turns[1]), static_cast<long long>(Turns[2]), static_cast<long long>(Turns[3]));
		// (much of what happens here has every line laid again whichever way; how much is spared in play, the world tells)
		Expect(InSight > 0 && Turns[1] * 4 < Turns[0] * 3, "with the switch at 1 as many points are turned over", Turns[1], Turns[0]);
	}
	if (Wrong != 0 || Stand::Faults != 0)
	{
		std::printf("FAILED: %lld wrong, %lld faults\n", static_cast<long long>(Wrong), static_cast<long long>(Stand::Faults));
		return 1;
	}
	std::printf("PASS: the same lines in every picture, whatever the switch\n");
	return 0;
}
