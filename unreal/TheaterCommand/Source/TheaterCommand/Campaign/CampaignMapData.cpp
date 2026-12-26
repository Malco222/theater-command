#include "Campaign/CampaignMapData.h"

#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TheaterCommand.h"
#include "Campaign/TheaterSpeed.h"
#include "Release2Ship.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool ReadJsonFile(const FString& Path, TSharedPtr<FJsonObject>& OutObject, FString& OutError)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			OutError = FString::Printf(TEXT("Could not read %s"), *Path);
			return false;
		}
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, OutObject) || !OutObject.IsValid())
		{
			OutError = FString::Printf(TEXT("%s is not valid JSON"), *Path);
			return false;
		}
		return true;
	}

	bool ReadRing(const TArray<TSharedPtr<FJsonValue>>& Points, TArray<FVector2D>& OutRing)
	{
		OutRing.Reset(Points.Num());
		for (const TSharedPtr<FJsonValue>& Point : Points)
		{
			const TArray<TSharedPtr<FJsonValue>>* Pair = nullptr;
			if (!Point->TryGetArray(Pair) || Pair->Num() < 2)
			{
				return false;
			}
			OutRing.Emplace((*Pair)[0]->AsNumber(), (*Pair)[1]->AsNumber());
		}
		return OutRing.Num() >= 3;
	}

	double RingArea(const TArray<FVector2D>& Ring)
	{
		double Sum = 0.0;
		for (int32 i = 0, n = Ring.Num(); i < n; ++i)
		{
			const FVector2D& A = Ring[i];
			const FVector2D& B = Ring[(i + 1) % n];
			Sum += A.X * B.Y - B.X * A.Y;
		}
		return Sum * 0.5;
	}

	FVector2D RingCentroid(const TArray<FVector2D>& Ring)
	{
		double Area = 0.0, Cx = 0.0, Cy = 0.0;
		for (int32 i = 0, n = Ring.Num(); i < n; ++i)
		{
			const FVector2D& A = Ring[i];
			const FVector2D& B = Ring[(i + 1) % n];
			const double Cross = A.X * B.Y - B.X * A.Y;
			Area += Cross;
			Cx += (A.X + B.X) * Cross;
			Cy += (A.Y + B.Y) * Cross;
		}
		if (FMath::Abs(Area) < 1e-9)
		{
			return Ring[0];
		}
		return FVector2D(Cx / (3.0 * Area), Cy / (3.0 * Area));
	}
}

FString FCampaignMapData::ResolveDataFile(const FString& FileName, const FString& RepoRelativeDir)
{
	const FString Packaged = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/Campaign"), FileName);
	if (IFileManager::Get().FileExists(*Packaged))
	{
		return Packaged;
	}
	const FString Repo = FPaths::Combine(FPaths::ProjectDir(), TEXT("../.."), RepoRelativeDir, FileName);
	return FPaths::ConvertRelativePathToFull(Repo);
}

// ---- (The front door, 25 November 2026) Which map this run lays: FChartChoice ---------------------------------------

namespace
{
	/**
	 * Whether a player who has chosen nothing gets the whole world: the release 2 ship list's row "far"
	 * (Release2Ship.cpp), the one switch for it. Off today. The ship list turns it on once the whole world has passed
	 * the Mac and the art director; until then the whole world is the player's own choice under OPTIONS ("The map: the
	 * whole world"), which wins either way. -TheaterR2Off and -TheaterR2Without=far hold it back for a run.
	 *
	 * That row is the switch to turn for it, and data/campaign/stage.json is not: stage.json is read where the game's
	 * own files lie beside it, which a packaged game has not, and a player who switched the row OFF would then be told
	 * nothing while the rules played the whole world over a smaller table (the screen would say they do not agree, and
	 * no war could be begun).
	 */
	bool WholeWorldByDefault()
	{
		return Release2Ship::Ships(Release2Ship::EKind::Option, TEXT("wholeworld"));
	}

	/** The player's kept choice of map: a small file of its own beside the options, as the month at sea's is (subscene.json). */
	FString ChartFile()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Campaign"), TEXT("chart.json"));
	}

	/** What is kept for the next start (true: the whole world): as read when the wish was made, and as the player has changed it since. */
	bool& KeptWhole()
	{
		static bool bKept = false;
		return bKept;
	}

	/** Whether the last press of the OPTIONS row could not be kept (chart.json could not be written): the row says so until a press is kept. */
	bool& KeepRefused()
	{
		static bool bRefused = false;
		return bRefused;
	}

	/**
	 * data/campaign/stage.json "far". It is the rules' own switch, read when their bundle is built (src/campaign/stage.ts);
	 * the table reads the same file, so that it knows which map the rules play where they are told nothing. It is read
	 * where it always was read, beside -TheaterWorld and nowhere else, so that a launch of Europe alone opens the files
	 * it always opened and no others.
	 */
	bool ReadStageFar()
	{
		TSharedPtr<FJsonObject> Stage;
		FString Ignored;
		bool bOn = false;
		const FString StagePath = FCampaignMapData::ResolveDataFile(TEXT("stage.json"), TEXT("data/campaign"));
		return FPaths::FileExists(StagePath) && ReadJsonFile(StagePath, Stage, Ignored) && Stage->TryGetBoolField(TEXT("far"), bOn) && bOn;
	}

	/** The wish, made once: see FCampaignMapData::ChartChoice for the order it is read in. */
	FChartChoice MakeChartWish()
	{
		FChartChoice Wish;
		Wish.bWideAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterWorld"));
		Wish.bStageFar = Wish.bWideAsked && ReadStageFar(); // (read beside -TheaterWorld, where it always was read, and nowhere else)
#if !UE_BUILD_SHIPPING
		// First, in a development build: -TheaterFar beside -TheaterWorld is the whole world for this run, as it was
		// before the door. (Alone it does nothing, as before.)
		Wish.bForced = Wish.bWideAsked && FParse::Param(FCommandLine::Get(), TEXT("TheaterFar"));
#endif
		// Last, where the player has kept nothing: the game's own default, and stage.json "far" beside -TheaterWorld
		// as it always was.
		KeptWhole() = WholeWorldByDefault() || (Wish.bWideAsked && Wish.bStageFar);
		// Between them, the player's kept choice. (A test run, IsTestRun, starts from the choice as it comes, whatever he
		// has kept, so that its pictures and steps are the same every time and lay the map their launch words ask for.)
		const FString Kept = ChartFile();
		TSharedPtr<FJsonObject> Object;
		FString Ignored;
		bool bChosen = false;
		if (!FCampaignMapData::IsTestRun() && FPaths::FileExists(Kept) && ReadJsonFile(Kept, Object, Ignored) && Object->TryGetBoolField(TEXT("whole"), bChosen))
		{
			KeptWhole() = bChosen;
		}
		Wish.bWholeWished = Wish.bForced || KeptWhole();
		return Wish;
	}

	/** The run's one record of its map: the wish, made the first time anyone asks, and what LoadMap then laid. */
	FChartChoice& TheChart()
	{
		static FChartChoice Choice = MakeChartWish();
		return Choice;
	}
}

const FChartChoice& FCampaignMapData::ChartChoice()
{
	return TheChart();
}

FChartChoice FCampaignMapData::ChartForeseen()
{
	FChartChoice Seen = TheChart();
	if (!Seen.bLaid)
	{
		// (As Load has it: the whole world brings the wider chart with it, and is laid only where its chart is there.)
		Seen.bWholeLaid = Seen.bWholeWished && HasWholeChart();
		Seen.bWideLaid = Seen.bWideAsked || Seen.bWholeWished;
		Seen.bLaid = true;
	}
	return Seen;
}

bool FCampaignMapData::ChartKept()
{
	TheChart(); // (the wish is made first: making it reads what is kept)
	return KeptWhole();
}

bool FCampaignMapData::KeepChart(bool bWhole)
{
	TheChart(); // (the wish is made first, from what was kept before this press)
	if (IsTestRun())
	{
		KeptWhole() = bWhole;
		return true; // (the player's file is his: a test run remembers the press for the run alone)
	}
	// The choice is the file: where it could not be written, it is not taken, so that the row never says ON for a next
	// start that would lay the other map.
	if (!FFileHelper::SaveStringToFile(FString::Printf(TEXT("{\"whole\":%s}\n"), bWhole ? TEXT("true") : TEXT("false")), *ChartFile(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogTheater, Warning, TEXT("The choice of map could not be kept in %s: the next start lays the map this one laid."), *ChartFile());
		KeepRefused() = true;
		return false;
	}
	KeepRefused() = false;
	KeptWhole() = bWhole;
	return true;
}

bool FCampaignMapData::IsTestRun()
{
	// (The same runs GetOptions counts as a test run when it lays the ship list's held rows, CampaignPlayerController.cpp.)
	const TCHAR* const Line = FCommandLine::Get();
	FString Run;
	return FParse::Value(Line, TEXT("TheaterShots="), Run, false) || FParse::Value(Line, TEXT("TheaterSteps="), Run, false)
		|| FParse::Param(Line, TEXT("TheaterKeepOptions")) || FParse::Param(Line, TEXT("TheaterR2Rows"));
}

bool FCampaignMapData::ChartKeepRefused()
{
	return KeepRefused();
}

bool FCampaignMapData::HasWholeChart()
{
	// (Asked by the OPTIONS row and by the door's note, every time the screen is laid out: the disk is read once a run.
	// A chart that is in the build is in it for the whole run, as the map laid from it is.)
	static const bool bHas = FPaths::FileExists(ResolveDataFile(TEXT("world-whole.json"), TEXT("src/generated")));
	return bHas;
}

bool FCampaignMapData::FarSwitch()
{
	// (Release 2, the whole world.) It read stage.json and -TheaterFar itself. Since the front door there is one answer,
	// made once (ChartChoice): the player's choice under OPTIONS stands between those two.
	return TheChart().bWholeWished;
}

void FCampaignMapData::TellChart() const
{
	// (The front door.) What the table laid, written down for everyone who asks after this: the session tells the rules,
	// the saves take their names from it, and the OPTIONS row says it.
	FChartChoice& Choice = TheChart();
	Choice.bLaid = true;
	Choice.bWideLaid = bWorld;
	Choice.bWholeLaid = bFar;
}

bool FCampaignMapData::Load(FString& OutError, bool bAhead)
{
	bLoaded = false;
	Land.Reset();
	Regions.Reset();
	GridNX = GridNY = 0; // (the squares list provinces by their place in Regions: none until it is read again)
	GridStart.Reset();
	GridRegions.Reset();
	Nations.Reset();
	Corps.Reset();
	Seas.Reset();
	RegionByName.Reset();

	const FString MapPath = ResolveDataFile(TEXT("campaign-map.json"), TEXT("src/generated"));
	const FString NationsPath = ResolveDataFile(TEXT("nations.json"), TEXT("data/campaign"));
	const FString SetupPath = ResolveDataFile(TEXT("setup-1939.json"), TEXT("data/campaign"));
	SourceDescription = FPaths::GetPath(MapPath);

	if (!LoadMap(MapPath, OutError, bAhead) || !LoadNations(NationsPath, OutError) || !LoadSetup(SetupPath, OutError))
	{
		return false;
	}
	if (bWorld && Regions.Num() > FirstBeyond)
	{
		// (the countries that exist only on the wider chart: Canada, Mexico, Cuba)
		FString Ignored;
		LoadNations(ResolveDataFile(TEXT("world.json"), TEXT("data/campaign")), Ignored);
		if (bFar)
		{
			// (Release 2) and those of the far side, each file's "world.nations" as the rules lay them (far-rows.ts):
			// Japan; China, Australia, New Zealand, Thailand, Manchukuo, Mongolia; South Africa, Saudi Arabia,
			// Afghanistan, Yemen, Nepal, Liberia. Their colours are the art director's ruling 209 (Japan's red Brian's).
			LoadNations(ResolveDataFile(TEXT("far-world.json"), TEXT("data/campaign")), Ignored);
			LoadNations(ResolveDataFile(TEXT("far-seats-pacific.json"), TEXT("data/campaign")), Ignored);
			LoadNations(ResolveDataFile(TEXT("far-seats-globe.json"), TEXT("data/campaign")), Ignored);
			// (A country the rules make bare, with no row in any file, as world.ts standInCountries does: Tibet's is the
			// rules' own colour; any other takes the rules' grey, so that every province is somebody's on the table.)
			static const TCHAR* StandIns[][3] = { { TEXT("TIB"), TEXT("Tibet"), TEXT("8F6F5A") } };
			int32 Bare = 0;
			for (int32 Id = FirstBeyond; Id < Regions.Num(); ++Id)
			{
				const FString& Owner = Regions[Id].Owner;
				if (Owner.IsEmpty() || Nations.Contains(Owner))
				{
					continue;
				}
				FCampaignNation Nation;
				Nation.Tag = Owner;
				Nation.Name = Owner;
				Nation.Color = FColor::FromHex(TEXT("8A8A80"));
				for (const auto& Row : StandIns)
				{
					if (Owner == Row[0])
					{
						Nation.Name = Row[1];
						Nation.Color = FColor::FromHex(Row[2]);
					}
				}
				Nations.Add(Owner, MoveTemp(Nation));
				++Bare;
			}
			UE_LOG(LogTheater, Display, TEXT("The far side: %d countries in all, %d of them with no row of their own"), Nations.Num(), Bare);
		}
	}

	RuleRegionGrid();
	bLoaded = true;
	UE_LOG(LogTheater, Log, TEXT("Campaign data: %d regions, %d nations, %d corps, %d seas, %d landmasses (from %s)"),
		Regions.Num(), Nations.Num(), Corps.Num(), Seas.Num(), Land.Num(), *SourceDescription);
	return true;
}

bool FCampaignMapData::LoadMap(const FString& Path, FString& OutError, bool bAhead)
{
	TSharedPtr<FJsonObject> Root;
	if (!ReadJsonFile(Path, Root, OutError))
	{
		return false;
	}

	Width = Root->GetNumberField(TEXT("width"));
	Height = Root->GetNumberField(TEXT("height"));
	// The world the map lies in: itself, or (with -TheaterWorld) the frame of the whole-world map with Europe set in it.
	// (The front door.) Which it is comes from the run's one answer, made once (ChartChoice). The whole world brings the
	// wider chart with it, whether -TheaterWorld was given or not; without the whole world, bWorld is what it always was.
	const FChartChoice& Choice = TheChart();
	bWorld = Choice.bWideAsked || Choice.bWholeWished;
	bFar = Choice.bWholeWished;
	WorldMinX = bWorld ? -500.0 : 0.0;
	WorldMinY = 0.0;
	WorldWidth = bWorld ? 9256.14 : Width;
	WorldHeight = bWorld ? 5096.0 : Height;
	ShiftX = bWorld ? 500.0 : 0.0;

	for (const TSharedPtr<FJsonValue>& PolyValue : Root->GetArrayField(TEXT("land")))
	{
		const TArray<TSharedPtr<FJsonValue>>& Rings = PolyValue->AsArray();
		if (Rings.Num() == 0)
		{
			continue;
		}
		TArray<FVector2D> Ring;
		if (ReadRing(Rings[0]->AsArray(), Ring))
		{
			Land.Add(MoveTemp(Ring));
		}
	}

	auto ReadRegions = [this](const TArray<TSharedPtr<FJsonValue>>& RegionValues)
	{
	for (const TSharedPtr<FJsonValue>& RegionValue : RegionValues)
	{
		const TSharedPtr<FJsonObject> Obj = RegionValue->AsObject();
		FCampaignRegion Region;
		Region.Id = Obj->GetIntegerField(TEXT("id"));
		Region.Name = Obj->GetStringField(TEXT("name"));
		Region.Owner = Obj->GetStringField(TEXT("owner"));
		Region.Home = Region.Owner;
		Region.Terrain = Obj->GetStringField(TEXT("terrain"));
		Region.VictoryPoints = Obj->GetIntegerField(TEXT("vp"));
		Region.Factories = Obj->GetIntegerField(TEXT("fac"));
		Region.Center = FVector2D(Obj->GetNumberField(TEXT("x")), Obj->GetNumberField(TEXT("y")));
		Region.Centroid = Region.Center;

		const TSharedPtr<FJsonObject>* Flags = nullptr;
		if (Obj->TryGetObjectField(TEXT("flags"), Flags))
		{
			Region.bCapital = (*Flags)->HasField(TEXT("cap"));
			Region.bPort = (*Flags)->HasField(TEXT("port"));
			Region.bOil = (*Flags)->HasField(TEXT("oil"));
			Region.bOre = (*Flags)->HasField(TEXT("ore"));
			Region.bDepot = (*Flags)->HasField(TEXT("depot"));
			Region.bColony = (*Flags)->HasField(TEXT("col"));
			Region.bIslet = (*Flags)->HasField(TEXT("islet"));
			const TArray<TSharedPtr<FJsonValue>>* Fort = nullptr;
			if ((*Flags)->TryGetArrayField(TEXT("fort"), Fort) && Fort->Num() > 0)
			{
				Region.FortLevel = FMath::RoundToInt32((*Fort)[0]->AsNumber());
			}
		}

		double BestArea = 0.0;
		for (const TSharedPtr<FJsonValue>& PolyValue : Obj->GetArrayField(TEXT("polys")))
		{
			const TArray<TSharedPtr<FJsonValue>>& Rings = PolyValue->AsArray();
			if (Rings.Num() == 0)
			{
				continue;
			}
			TArray<FVector2D> Ring;
			if (!ReadRing(Rings[0]->AsArray(), Ring))
			{
				continue;
			}
			const double Area = FMath::Abs(RingArea(Ring));
			Region.Area += Area;
			if (Area > BestArea)
			{
				BestArea = Area;
				Region.Centroid = RingCentroid(Ring);
			}
			for (const FVector2D& P : Ring)
			{
				Region.Bounds += P;
			}
			Region.Polygons.Add(MoveTemp(Ring));
		}

		for (const TSharedPtr<FJsonValue>& N : Obj->GetArrayField(TEXT("nb")))
		{
			Region.Neighbors.Add(FMath::RoundToInt32(N->AsNumber()));
		}

		RegionByName.Add(Region.Name, Regions.Num());
		Regions.Add(MoveTemp(Region));
	}
	};
	ReadRegions(Root->GetArrayField(TEXT("regions")));

	const TSharedPtr<FJsonObject>* SeasObj = nullptr;
	if (Root->TryGetObjectField(TEXT("seas"), SeasObj))
	{
		for (const TSharedPtr<FJsonValue>& ZoneValue : (*SeasObj)->GetArrayField(TEXT("zones")))
		{
			const TSharedPtr<FJsonObject> Zone = ZoneValue->AsObject();
			FCampaignSeaZone Sea;
			Sea.Name = Zone->GetStringField(TEXT("name"));
			Sea.Center = FVector2D(Zone->GetNumberField(TEXT("x")), Zone->GetNumberField(TEXT("y")));
			Seas.Add(MoveTemp(Sea));
		}
	}

	Charted = FBox2D(FVector2D(0.0, 0.0), FVector2D(Width, Height));
	FirstBeyond = Regions.Num();
	LandHoles.Reset();
	Lakes.Reset();
	if (bWorld)
	{
		// (Rules version 74) The wider chart.
		// (Rules Version 85, 18 November 2026: the rules read the Americas with their 339 cities, 540 provinces in all,
		// from world-americas.json, a file of the same form. The game went on reading world-map.json and its 201, so an
		// army that marched into a city stood on ground the table did not have and was nowhere to be seen. The table
		// reads the file the rules read; the old one only where the new is not there.)
		// (Release 2) With the far side on, the whole world's chart, world-whole.json, which the rules read then
		// (src/campaign/world.ts WORLD_MAP): the same form, the Americas' 540 provinces with the same numbers, and
		// Asia, the Indies, the Pacific and the rest of the globe after them, 1,692 in all.
		FString WidePath = ResolveDataFile(bFar ? TEXT("world-whole.json") : TEXT("world-americas.json"), TEXT("src/generated"));
		if (bFar && !FPaths::FileExists(WidePath))
		{
			UE_LOG(LogTheater, Warning, TEXT("The far side is on but there is no whole-world chart at %s: the table keeps the Americas'."), *WidePath);
			WidePath = ResolveDataFile(TEXT("world-americas.json"), TEXT("src/generated"));
			// (The front door.) What is laid is then the Americas' map and nothing of the far side: its countries are
			// not read, the eye keeps the Americas' seam, and the rules, the saves and the OPTIONS row are told so
			// (FChartChoice). Before, the table went on as if the far side were on, over a chart that did not have it.
			bFar = false;
		}
		if (!FPaths::FileExists(WidePath))
		{
			WidePath = ResolveDataFile(TEXT("world-map.json"), TEXT("src/generated"));
		}
		TSharedPtr<FJsonObject> Wide;
		FString WideError;
		if (ReadJsonFile(WidePath, Wide, WideError))
		{
			const TSharedPtr<FJsonObject>* Frame = nullptr;
			if (Wide->TryGetObjectField(TEXT("frame"), Frame))
			{
				Charted = FBox2D(FVector2D((*Frame)->GetNumberField(TEXT("x0")), (*Frame)->GetNumberField(TEXT("y0"))), FVector2D((*Frame)->GetNumberField(TEXT("x1")), (*Frame)->GetNumberField(TEXT("y1"))));
			}
			for (const TSharedPtr<FJsonValue>& PolyValue : Wide->GetArrayField(TEXT("land")))
			{
				// (the first ring is the coast; any after it are waters cut out of the land)
				const TArray<TSharedPtr<FJsonValue>>& Rings = PolyValue->AsArray();
				for (int32 K = 0; K < Rings.Num(); ++K)
				{
					TArray<FVector2D> Ring;
					if (ReadRing(Rings[K]->AsArray(), Ring))
					{
						(K == 0 ? Land : LandHoles).Add(MoveTemp(Ring));
					}
				}
			}
			ReadRegions(Wide->GetArrayField(TEXT("regions")));
			// (Release 2, the far side.) The chart's "joins": the land borders between one of Europe's provinces and a
			// far one (Gorky and Ulyanovsk), and between the Yukon and Alaska, which no province's own nb carries. The
			// rules add them to both (world.ts attachWorld). So does the table, or a gun does not face a foe across the
			// old map's edge, a town has no road that way and a camp does not turn to it. All but the pairs that lie a
			// world apart on the chart (the Yukon and Alaska, over its seam at 141 W): what the table lays between two
			// neighbours it lays straight from one to the other, which there is the long way round, until what is laid
			// once is laid in both turns of the world.
			const TArray<TSharedPtr<FJsonValue>>* Joins = nullptr;
			if (bFar && Wide->TryGetArrayField(TEXT("joins"), Joins))
			{
				int32 Joined = 0, Over = 0;
				for (const TSharedPtr<FJsonValue>& JoinValue : *Joins)
				{
					const TArray<TSharedPtr<FJsonValue>>* Pair = nullptr;
					if (!JoinValue.IsValid() || !JoinValue->TryGetArray(Pair) || Pair->Num() != 2)
					{
						continue;
					}
					const int32 A = FMath::RoundToInt32((*Pair)[0]->AsNumber()), B = FMath::RoundToInt32((*Pair)[1]->AsNumber());
					if (A == B || !Regions.IsValidIndex(A) || !Regions.IsValidIndex(B))
					{
						continue;
					}
					if (WorldWidth > 0.0 && FMath::Abs(Regions[A].Center.X - Regions[B].Center.X) > WorldWidth * 0.5)
					{
						++Over;
						continue;
					}
					Regions[A].Neighbors.AddUnique(B);
					Regions[B].Neighbors.AddUnique(A);
					++Joined;
				}
				UE_LOG(LogTheater, Log, TEXT("The far side: %d of the chart's joins read into the table's neighbours (%d over the chart's seam left as they were)."), Joined, Over);
			}
			const TSharedPtr<FJsonObject>* WideSeas = nullptr;
			if (Wide->TryGetObjectField(TEXT("seas"), WideSeas))
			{
				// (Europe's seas keep their numbers, and the oceans follow)
				Seas.Reset();
				for (const TSharedPtr<FJsonValue>& ZoneValue : (*WideSeas)->GetArrayField(TEXT("zones")))
				{
					const TSharedPtr<FJsonObject> Zone = ZoneValue->AsObject();
					FCampaignSeaZone Sea;
					Sea.Name = Zone->GetStringField(TEXT("name"));
					Sea.Center = FVector2D(Zone->GetNumberField(TEXT("x")), Zone->GetNumberField(TEXT("y")));
					Seas.Add(MoveTemp(Sea));
				}
			}
			const TArray<TSharedPtr<FJsonValue>>* LakeValues = nullptr;
			if (Wide->TryGetArrayField(TEXT("lakes"), LakeValues))
			{
				for (const TSharedPtr<FJsonValue>& LakeValue : *LakeValues)
				{
					const TSharedPtr<FJsonObject> Obj = LakeValue->AsObject();
					FCampaignLake Lake;
					Lake.Name = Obj->GetStringField(TEXT("name"));
					Lake.Level = Obj->GetNumberField(TEXT("level"));
					Lake.Label = FVector2D(Obj->GetNumberField(TEXT("x")), Obj->GetNumberField(TEXT("y")));
					ReadRing(Obj->GetArrayField(TEXT("outline")), Lake.Outline);
					Lakes.Add(MoveTemp(Lake));
				}
			}
			RuledRivers.Reset();
			RuledBroad.Reset();
			int32 Streams = 0;
			{
				TSharedPtr<FJsonObject> Waters;
				FString WatersError;
				const TArray<TSharedPtr<FJsonValue>>* RiverValues = nullptr;
				// (and the rivers the rules cross: world-americas-rivers.json with the cities, 165 where there were 15. Each has
				// a class: a great or a middle river is water with banks; a small one is a stream, which the art director
				// has ruled is paint on the ground and no obstacle. Streams are left out here until that paint is built.)
				// (Release 2: with the far side on, world-whole-rivers.json, the Americas' rivers and the far side's after them)
				FString WatersPath = ResolveDataFile(TEXT("world-americas-rivers.json"), TEXT("src/generated"));
				if (WidePath.EndsWith(TEXT("world-whole.json")))
				{
					const FString WholeWaters = ResolveDataFile(TEXT("world-whole-rivers.json"), TEXT("src/generated"));
					WatersPath = FPaths::FileExists(WholeWaters) ? WholeWaters : WatersPath;
				}
				if (!FPaths::FileExists(WatersPath))
				{
					WatersPath = ResolveDataFile(TEXT("world-rivers.json"), TEXT("src/generated"));
				}
				if (ReadJsonFile(WatersPath, Waters, WatersError) && Waters->TryGetArrayField(TEXT("rivers"), RiverValues))
				{
					for (const TSharedPtr<FJsonValue>& RiverValue : *RiverValues)
					{
						FString Class;
						if (RiverValue->AsObject()->TryGetStringField(TEXT("class"), Class) && Class == TEXT("small"))
						{
							++Streams;
							continue;
						}
						TArray<FVector2D> Course;
						if (ReadRing(RiverValue->AsObject()->GetArrayField(TEXT("pts")), Course) || Course.Num() >= 2)
						{
							RuledRivers.Add(MoveTemp(Course));
							RuledBroad.Add(RiverBroad(RiverValue->AsObject()->GetStringField(TEXT("name"))));
						}
					}
				}
			}
			UE_LOG(LogTheater, Display, TEXT("The wider chart: %d provinces beyond Europe (from %d), %d lands, %d waters cut out of them, %d lakes named, %d seas, %d rivers the rules cross (%d streams left out), from %s"),
				Regions.Num() - FirstBeyond, FirstBeyond, Land.Num(), LandHoles.Num(), Lakes.Num(), Seas.Num(), RuledRivers.Num(), Streams, *FPaths::GetCleanFilename(WidePath));
		}
		else
		{
			UE_LOG(LogTheater, Warning, TEXT("No wider chart at %s (%s): the world beyond Europe has no provinces."), *WidePath, *WideError);
		}
	}
	if (!bAhead)
	{
		TellChart(); // (what the table laid: written down here, or by the table itself where it was read ahead)
	}
	if (Choice.bWholeWished)
	{
		UE_LOG(LogTheater, Display, TEXT("The map: the whole world was wished for this run (%s), and the table laid %s."),
			Choice.bForced ? TEXT("-TheaterFar") : TEXT("the choice kept under OPTIONS, the game's default or stage.json"),
			bFar ? TEXT("it") : TEXT("Europe and the Americas, for the whole world's chart is not in this build"));
	}
	if (Regions.Num() == 0 || Width <= 0.0 || Height <= 0.0)
	{
		OutError = FString::Printf(TEXT("%s has no regions"), *Path);
		return false;
	}
	return true;
}

double FCampaignMapData::RiverBroad(const FString& Name)
{
	static const TSet<FString> Great = { TEXT("Rhine"), TEXT("Danube"), TEXT("Vistula"), TEXT("Dnieper"), TEXT("Volga"), TEXT("Don"), TEXT("Elbe"), TEXT("Oder"), TEXT("Loire"), TEXT("Seine"),
		TEXT("Rhone"), TEXT("Po"), TEXT("Nile"), TEXT("Dvina"), TEXT("Niemen"), TEXT("Bug"), TEXT("Dniester"),
		TEXT("Mississippi"), TEXT("Missouri"), TEXT("Ohio"), TEXT("St Lawrence"), TEXT("Columbia"),
		TEXT("Madeira"), TEXT("Paraguay"), TEXT("Uruguay"), TEXT("Magdalena"),
		// (Release 2, the far side: the rivers its chart calls great)
		TEXT("Yellow River"), TEXT("Amur"), TEXT("Mekong"), TEXT("Irrawaddy"), TEXT("Lena"), TEXT("Middle Volga"), TEXT("Lower Volga"),
		TEXT("Irtysh"), TEXT("Ob"), TEXT("Yenisei"), TEXT("Indus"), TEXT("Ganges"), TEXT("Brahmaputra"), TEXT("Upper Nile"), TEXT("White Nile"),
		TEXT("Niger"), TEXT("Congo"), TEXT("Zambezi") };
	// (The art director's round 31: the Amazon's trunk is about three times the common great river at Manaus, and
	// wider toward its mouth; the Madeira one and a half to two times. A river as broad as the rest read as a road.)
	// (her round 33: the trunk's mean is twice what it was)
	// (Release 2: the Yangtze below the gorges is as broad as the Parana, its mouth a sea of brown water)
	return Name == TEXT("Amazon") ? 4.4 : Name == TEXT("Madeira") ? 1.1 : Name == TEXT("Parana") || Name == TEXT("Orinoco") || Name == TEXT("Yangtze") ? 0.85 : Great.Contains(Name) ? 0.625 : 0.425;
}

bool FCampaignMapData::IsCharted(double X, double Y) const
{
	if (Y < Charted.Min.Y || Y > Charted.Max.Y)
	{
		return false;
	}
	for (int32 Turn = -1; Turn <= 1; ++Turn)
	{
		const double Turned = X + Turn * WorldWidth;
		if (Turned >= Charted.Min.X && Turned <= Charted.Max.X)
		{
			return true;
		}
		if (!bWorld)
		{
			break;
		}
	}
	return false;
}

bool FCampaignMapData::LoadNations(const FString& Path, FString& OutError)
{
	TSharedPtr<FJsonObject> Root;
	if (!ReadJsonFile(Path, Root, OutError))
	{
		return false;
	}
	// (the nations' own file has them at its top; the wider chart's file keeps its countries under "nations", and the
	// far side's files under "world" and "nations" in it)
	const TSharedPtr<FJsonObject>* Inner = nullptr;
	const TSharedPtr<FJsonObject>* WorldPart = nullptr;
	const TSharedPtr<FJsonObject> From = Root->TryGetObjectField(TEXT("nations"), Inner) ? *Inner
		: Root->TryGetObjectField(TEXT("world"), WorldPart) && (*WorldPart)->TryGetObjectField(TEXT("nations"), Inner) ? *Inner : Root;
	for (const auto& Pair : From->Values)
	{
		const FString Key(Pair.Key.ToView());
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (Key.StartsWith(TEXT("_")) || !Pair.Value.IsValid() || !Pair.Value->TryGetObject(Obj) || Nations.Contains(Key))
		{
			continue;
		}
		FCampaignNation Nation;
		Nation.Tag = Key;
		Nation.Name = (*Obj)->GetStringField(TEXT("name"));
		(*Obj)->TryGetStringField(TEXT("adj"), Nation.Adjective);
		(*Obj)->TryGetStringField(TEXT("align"), Nation.Alignment);
		FString Hex;
		if ((*Obj)->TryGetStringField(TEXT("color"), Hex))
		{
			Nation.Color = FColor::FromHex(Hex);
		}
		Nations.Add(Nation.Tag, MoveTemp(Nation));
	}
	if (Nations.Num() == 0)
	{
		OutError = FString::Printf(TEXT("%s has no nations"), *Path);
		return false;
	}
	// The table's own paints. The colours in the data are chosen for a flat map on a screen; under the room's warm
	// lamp a grey reads as bare paper, so ground held by a grey country looked as if nobody held it. These are
	// the same countries' colours mixed stronger, so that ground always shows whose it is.
	static const TCHAR* TablePaints[][2] =
	{
		// (deepened by the art director, 2026-11-13, so that each holds up as a stain over real ground)
		{ TEXT("GER"), TEXT("545C68") }, { TEXT("POL"), TEXT("B85464") }, { TEXT("FRA"), TEXT("466CB0") }, { TEXT("SOV"), TEXT("9C3A2E") },
		{ TEXT("UK"), TEXT("B04A3E") }, { TEXT("ITA"), TEXT("548C5C") }, { TEXT("ROM"), TEXT("C4B048") }, { TEXT("BEL"), TEXT("CEA834") },
		{ TEXT("NED"), TEXT("D68230") }, { TEXT("HUN"), TEXT("B08C5C") }, { TEXT("SWE"), TEXT("CCB85C") },
		{ TEXT("DEN"), TEXT("B26084") }, { TEXT("YUG"), TEXT("607CA8") },
		// (The twelve small republics of Latin America, which the rules give one parchment between them: the art
		// director's picks of 15 November 2026, provisional until Brian approves them. Panama's plum also sets the
		// Canal Zone apart from the American olive.)
		{ TEXT("GUA"), TEXT("9383C4") }, { TEXT("ELS"), TEXT("C98494") }, { TEXT("HON"), TEXT("9DBD8C") }, { TEXT("NIC"), TEXT("BF7F73") },
		{ TEXT("COS"), TEXT("7FAE8C") }, { TEXT("PAN"), TEXT("A8607F") }, { TEXT("HAI"), TEXT("8FBA7A") }, { TEXT("DOM"), TEXT("B08FB5") },
		{ TEXT("ECU"), TEXT("CF8F66") }, { TEXT("BOL"), TEXT("6FA58C") }, { TEXT("PAR"), TEXT("C4838F") },
		// (The art director's round 33: Uruguay's lilac came out a grey on the ground. Deeper, and laid thicker, as
		// Argentina's was: its squares are to be seen at about (126, 108, 178). Provisional until Brian approves.)
		{ TEXT("URU"), TEXT("5D3CCB") },
		// (The art director's round 31: Venezuela's turquoise read as shallow sea from the top, 6.9 from the water
		// beside it. Emerald, provisional until Brian approves it.)
		{ TEXT("VEN"), TEXT("1F9D6B") },
		// (The same round: Argentina's sky blue, deeper, laid 1.35 times thicker and beside the pampas' gold. The
		// colour itself, sky blue for Argentina, is Brian's to approve.)
		{ TEXT("ARG"), TEXT("2A7CDC") },
	};
	for (const auto& Paint : TablePaints)
	{
		if (FCampaignNation* Nation = Nations.Find(Paint[0]))
		{
			Nation->Color = FColor::FromHex(Paint[1]);
		}
	}
	// ("-TheaterPaint=ARG:3F86D0,URU:8C7AC0" on the command line tries another table paint for a country, for a picture)
	{
		FString Tried;
		if (FParse::Value(FCommandLine::Get(), TEXT("TheaterPaint="), Tried, false))
		{
			TArray<FString> Each;
			Tried.ParseIntoArray(Each, TEXT(","));
			for (const FString& One : Each)
			{
				FString TriedTag, TriedPaint;
				if (One.Split(TEXT(":"), &TriedTag, &TriedPaint))
				{
					if (FCampaignNation* Nation = Nations.Find(TriedTag))
					{
						Nation->Color = FColor::FromHex(TriedPaint);
					}
				}
			}
		}
	}
	// No stain is pale or washed out, or its country reads as snow or as bare table (the art director's rule,
	// 2026-11-13): none brighter than about 0.55, none with less colour in it than about 0.3. Germany's field
	// grey is the one exception.
	for (TPair<FString, FCampaignNation>& Pair : Nations)
	{
		if (Pair.Key == TEXT("GER"))
		{
			continue;
		}
		FLinearColor Seen(Pair.Value.Color.R / 255.0f, Pair.Value.Color.G / 255.0f, Pair.Value.Color.B / 255.0f);
		FLinearColor Hsv = Seen.LinearRGBToHSV(); // (hue, saturation and value of the colour as it is seen)
		if (Hsv.G < 0.3f)
		{
			Hsv.G = 0.3f;
			Seen = Hsv.HSVToLinearRGB();
		}
		const float Bright = 0.30f * Seen.R + 0.59f * Seen.G + 0.11f * Seen.B;
		if (Bright > 0.55f)
		{
			Seen *= 0.55f / Bright;
		}
		Pair.Value.Color = FColor(static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Seen.R * 255.0f), 0, 255)), static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Seen.G * 255.0f), 0, 255)), static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Seen.B * 255.0f), 0, 255)));
	}
	// "-TheaterColour=GER:3D4A54,SVK:7C8794" tries other paints without a rebuild.
	FString Tried;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterColour="), Tried, false))
	{
		TArray<FString> Pairs;
		Tried.ParseIntoArray(Pairs, TEXT(","));
		for (const FString& Pair : Pairs)
		{
			FString Tag, Hex;
			if (Pair.Split(TEXT(":"), &Tag, &Hex))
			{
				if (FCampaignNation* Nation = Nations.Find(Tag))
				{
					Nation->Color = FColor::FromHex(Hex);
				}
			}
		}
	}
	return true;
}

bool FCampaignMapData::LoadSetup(const FString& Path, FString& OutError)
{
	TSharedPtr<FJsonObject> Root;
	if (!ReadJsonFile(Path, Root, OutError))
	{
		return false;
	}
	// Each line is [nation, name, kind, divisions, region, options].
	for (const TSharedPtr<FJsonValue>& Line : Root->GetArrayField(TEXT("corps")))
	{
		const TArray<TSharedPtr<FJsonValue>>& Fields = Line->AsArray();
		if (Fields.Num() < 5)
		{
			continue;
		}
		FCampaignCorps Unit;
		Unit.Nation = Fields[0]->AsString();
		Unit.Name = Fields[1]->AsString();
		Unit.Kind = Fields[2]->AsString();
		Unit.Divisions = FMath::RoundToInt32(Fields[3]->AsNumber());
		const int32* RegionId = RegionByName.Find(Fields[4]->AsString());
		if (!RegionId)
		{
			UE_LOG(LogTheater, Warning, TEXT("Corps %s is in an unknown region %s"), *Unit.Name, *Fields[4]->AsString());
			continue;
		}
		Unit.RegionId = *RegionId;
		const TSharedPtr<FJsonObject>* Options = nullptr;
		if (Fields.Num() > 5 && Fields[5]->TryGetObject(Options))
		{
			(*Options)->TryGetStringField(TEXT("gen"), Unit.General);
		}
		Corps.Add(MoveTemp(Unit));
	}
	return true;
}

bool FCampaignMapData::PointInRing(const TArray<FVector2D>& Ring, double X, double Y)
{
	bool bInside = false;
	for (int32 i = 0, j = Ring.Num() - 1; i < Ring.Num(); j = i++)
	{
		const FVector2D& A = Ring[i];
		const FVector2D& B = Ring[j];
		if ((A.Y > Y) != (B.Y > Y) && X < (B.X - A.X) * (Y - A.Y) / (B.Y - A.Y) + A.X)
		{
			bInside = !bInside;
		}
	}
	return bInside;
}

void FCampaignMapData::RuleRegionGrid()
{
	GridNX = GridNY = 0;
	GridStart.Reset();
	GridRegions.Reset();
	FBox2D All(ForceInit);
	for (const FCampaignRegion& Region : Regions)
	{
		if (Region.Bounds.bIsValid)
		{
			All += Region.Bounds;
		}
	}
	if (!All.bIsValid)
	{
		return;
	}
	GridMin = All.Min;
	GridMax = All.Max;
	const FVector2D Size = All.GetSize();
	// (about 256 squares along the longer side: a province's bounds reach into a handful)
	GridCell = FMath::Max(FMath::Max(Size.X, Size.Y) / 256.0, 1.0e-3);
	GridNX = FMath::Clamp(FMath::FloorToInt32(Size.X / GridCell) + 1, 1, 4096);
	GridNY = FMath::Clamp(FMath::FloorToInt32(Size.Y / GridCell) + 1, 1, 4096);
	auto Square = [this](double V, double Min, int32 N)
	{
		return FMath::Clamp(FMath::FloorToInt32((V - Min) / GridCell), 0, N - 1);
	};
	TArray<int32> Count;
	Count.Init(0, GridNX * GridNY);
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		if (Pass == 1)
		{
			// (counted first, then laid out one list after another)
			GridStart.SetNumUninitialized(GridNX * GridNY + 1);
			GridStart[0] = 0;
			for (int32 Index = 0; Index < Count.Num(); ++Index)
			{
				GridStart[Index + 1] = GridStart[Index] + Count[Index];
				Count[Index] = 0;
			}
			GridRegions.SetNumUninitialized(GridStart.Last());
		}
		for (int32 Index = 0; Index < Regions.Num(); ++Index)
		{
			const FBox2D& Bounds = Regions[Index].Bounds;
			if (!Bounds.bIsValid)
			{
				continue;
			}
			const int32 I0 = Square(Bounds.Min.X, GridMin.X, GridNX), I1 = Square(Bounds.Max.X, GridMin.X, GridNX);
			const int32 J0 = Square(Bounds.Min.Y, GridMin.Y, GridNY), J1 = Square(Bounds.Max.Y, GridMin.Y, GridNY);
			for (int32 J = J0; J <= J1; ++J)
			{
				for (int32 I = I0; I <= I1; ++I)
				{
					const int32 Cell = J * GridNX + I;
					if (Pass == 1)
					{
						GridRegions[GridStart[Cell] + Count[Cell]] = Index; // (in the provinces' own order, as the whole list is read)
					}
					++Count[Cell];
				}
			}
		}
	}
}

int32 FCampaignMapData::FindRegionAt(double InX, double Y) const
{
	// (Speed, 18 November 2026: tc.Speed.RegionGrid. Every province of the world was looked at for each place asked
	// about; the rivers alone ask it for each point of their course whenever the haze moves. Now only the provinces
	// whose bounds reach into the place's square are, in the same order, so the same province is found: one whose
	// bounds hold the place reaches into its square.)
	const bool bGrid = GridNX > 0 && GridStart.Num() == GridNX * GridNY + 1 && TheaterSpeed::RegionGrid();
	// (on the whole-world map a place may be counted a turn of the world east or west of where its province is kept)
	for (int32 Turn = 0; Turn <= (bWorld ? 2 : 0); ++Turn)
	{
		const double X = InX + (Turn == 1 ? -WorldWidth : Turn == 2 ? WorldWidth : 0.0);
		const FVector2D P(X, Y);
		if (bGrid)
		{
			if (X < GridMin.X || X > GridMax.X || Y < GridMin.Y || Y > GridMax.Y)
			{
				continue; // (outside every province's bounds)
			}
			const int32 I = FMath::Clamp(FMath::FloorToInt32((X - GridMin.X) / GridCell), 0, GridNX - 1);
			const int32 J = FMath::Clamp(FMath::FloorToInt32((Y - GridMin.Y) / GridCell), 0, GridNY - 1);
			const int32 Cell = J * GridNX + I;
			for (int32 At = GridStart[Cell]; At < GridStart[Cell + 1]; ++At)
			{
				const FCampaignRegion& Region = Regions[GridRegions[At]];
				if (!Region.Bounds.IsInside(P))
				{
					continue;
				}
				for (const TArray<FVector2D>& Ring : Region.Polygons)
				{
					if (PointInRing(Ring, X, Y))
					{
						return Region.Id;
					}
				}
			}
			continue;
		}
		for (const FCampaignRegion& Region : Regions)
		{
			if (!Region.Bounds.bIsValid || !Region.Bounds.IsInside(P))
			{
				continue;
			}
			for (const TArray<FVector2D>& Ring : Region.Polygons)
			{
				if (PointInRing(Ring, X, Y))
				{
					return Region.Id;
				}
			}
		}
	}
	return INDEX_NONE;
}

FString FCampaignMapData::TerrainLabel(const FString& Terrain)
{
	if (Terrain == TEXT("plains")) return TEXT("Open country");
	if (Terrain == TEXT("hills")) return TEXT("Hills");
	if (Terrain == TEXT("forest")) return TEXT("Forest");
	if (Terrain == TEXT("mountain")) return TEXT("Mountains");
	if (Terrain == TEXT("urban")) return TEXT("City");
	if (Terrain == TEXT("desert")) return TEXT("Desert");
	if (Terrain == TEXT("marsh")) return TEXT("Marsh");
	return Terrain;
}

FString FCampaignMapData::CorpsKindLabel(const FString& Kind)
{
	if (Kind == TEXT("inf")) return TEXT("infantry");
	if (Kind == TEXT("mot")) return TEXT("motorized");
	if (Kind == TEXT("arm")) return TEXT("armoured");
	if (Kind == TEXT("art")) return TEXT("artillery");
	if (Kind == TEXT("cav")) return TEXT("cavalry");
	if (Kind == TEXT("mtn")) return TEXT("mountain");
	if (Kind == TEXT("fort")) return TEXT("fortress");
	return Kind;
}
