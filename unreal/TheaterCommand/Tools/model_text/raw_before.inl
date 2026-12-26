// The model's own read as it stood before tc.Speed.ModelFlat (Waste, 25 December 2026): Campaign/CampaignMiniatures.cpp
// of 3de75cba1, SchemeMonth and from FRaw to the end of ReadModelFile, kept here word for word. raw_test.cpp builds
// it beside the same lines as they stand today and holds every model file's read by the two against each other.
// Not part of the game: nothing includes it but that trial.
	int32 SchemeMonth(const FString& From)
	{
		FString YearText, MonthText;
		if (!From.Split(TEXT("-"), &YearText, &MonthText) || FCString::Atoi(*YearText) <= 0)
		{
			return INDEX_NONE;
		}
		return FCString::Atoi(*YearText) * 12 + FMath::Clamp(FCString::Atoi(*MonthText), 1, 12) - 1;
	}
	struct FRaw
	{
		TArray<FVector> Points, Facings;
		TArray<int32> Paints, Triangles;
		// (A worn figure, the soldiers' maker, 19 November 2026: the file's optional "shade" beside its paints, one
		// number for each point, 1 clean and less where the cloth is worn or stitched. Empty where the file has none.)
		TArray<float> Worn;
		// (where the model's maker says its markings go, on the right-hand side, and how high its roof is: a model
		// that does not say is marked by its outline)
		bool bMarks = false, bCross = false, bNumber = false; // (a lorry carries its nation's mark and no number; a gun carries neither)
		FVector Cross = FVector::ZeroVector, Number = FVector::ZeroVector;
		double CrossSize = 0.2, NumberHigh = 0.26, Roof = 0.0;
		double CrossLean = 0.13, NumberLean = 0.16; // (how far the plate each lies on leans back)
		// (An aircraft, from Tools/build_plane.py: the file says what colour each of its paints is, how worn the paint
		// is at each point, and where every marking goes, with the way the skin faces there and how round it is.)
		bool bAircraft = false, bNationPaint = false;
		// (A warship or a merchant from tools/battle-models (kind "ship"): the file gives each paint's own colour, by its
		// paint names (hull, upper, deck, steel, black, canvas, glass, ...), and at each point how worn and rust-streaked
		// it is, how sooted, and how salt-stained low on her sides. A ship carries no table markings.)
		bool bShip = false;
		TArray<int32> Salt;
		TArray<bool> ShipMetal, ShipPainted; // (by the file's paint_names: which paints are steel, and which painted steel that rusts and salts)
		TArray<bool> ShipPlanks; // (and which is a wooden deck's planks, for Battle/ShipPaintCore's deck under the sea battle's skin)
		FLinearColor Rust = FLinearColor(FColor::FromHex(TEXT("8A4E28")));
		// (A piece of the table that is nobody's vehicle and nobody's soldier, such as the agent: the file gives the
		// colour of each of its paints, and it takes no dust of the road, no markings and no wear.)
		bool bPiece = false;
		TArray<FLinearColor> PaintColours;
		TArray<int32> Wear, Blend, Soot; // (each 0 to 100 a point: chipped paint, how far into the second camouflage colour, exhaust soot)
		// (An aircraft: what each of its paints is to the dirt of the row flyPlaneGrit, an AirGrit::Role a paint, by the name
		// its file gives the paint, or by the plain build's eighteen where it names none. Read always, used with the row on;
		// not in RawHash, which the log prints as it always has.)
		TArray<uint8> GritRoles;
		// (An aircraft's paint by date, the aircraft modeller's "schemes" (the Mustang's, 22 November 2026): each stands
		// from its first month until the next begins, laid over the file's own colours paint by paint, and may give the
		// side number its own ink. Before the first, the file's own colours stand.)
		struct FScheme
		{
			TMap<int32, FLinearColor> Colours;
			bool bInk = false;
			FLinearColor Ink = FLinearColor::Black;
		};
		TArray<FScheme> Schemes;
		TArray<int32> SchemeFrom; // (each one's first month, as SchemeMonth counts it)
		// (A vehicle with a camouflage in fields: each point of its paint says how far it is into a field of the second
		// colour and of the third, and the thin lines that part the fields are a paint of their own.)
		bool bFields = false;
		TArray<int32> FieldA, FieldB;
		FLinearColor FieldColourA = FLinearColor::Black, FieldColourB = FLinearColor::Black, FieldStripe = FLinearColor::White;
		FLinearColor NumberInk = FLinearColor(FColor::FromHex(TEXT("F2F0E8"))); // what the side number is painted in: dark on a pale machine
		struct FMark
		{
			FString Tag;
			FVector At = FVector::ZeroVector, Facing = FVector::UpVector;
			double Radius = 0.3, Curve = 0.0;
			bool bBoth = false;
			// (a mark that fills a four-cornered place on the fin: its corners along the machine and up it, the lower
			// leading one first, then the lower trailing, the upper trailing and the upper leading)
			TArray<FVector2D> Quad;
			// (and its own stripes there, where its maker gave them: {"dir": "v" or "h", "bands": [colours]}, from the
			// leading edge or from the top, as the table's fin stripes)
			TArray<FLinearColor> Bands;
			bool bBandsUpright = true;
			FString Part; // (on a land vehicle: "turret" or "hull")
		};
		TArray<FMark> PlaneMarks;
		// (A land vehicle made from the vehicle modeller's battle model by Tools/battle_vehicle.py: its far mesh, the
		// file's own colour for each of its paints, the camouflage's blotches point by point in Blend, wear and soot
		// as an aircraft has them, and the places of its owner's marks, each side listed.)
		bool bBattle = false;
		TArray<FMark> LandMarks;
		// (the parse met a "schemes" section: SchemeFrom is to be published to SchemeMonths() by InstallRaw)
		bool bSchemes = false;
	};

	// (tc.Speed.ModelWarm: a model's file may be read aside. BuildRaw and ReadModelFile touch nothing but their own
	// arguments and run on the worker; everything else down to AdoptWarm is the game thread's alone.)
	// A model that is not there is remembered as nothing, and not looked for again.
	TMap<FString, TSharedPtr<FRaw>> Read;
	int64 InstalledBytes = 0; // (what the read models hold, by the points, triangles and paints, for tc.Speed.ModelWarmMB)

	/** ("-TheaterOldVehicles" stands the campaign's older miniature wherever one is kept beside the new one, in
	 * Models/Old: to show the two against each other and to time them. The parade can also name one outright,
	 * "Old/LightTank:BRA".) Read on the game thread before any worker is begun. */
	bool OldVehiclesFlag()
	{
		static const bool bOldVehicles = FParse::Param(FCommandLine::Get(), TEXT("TheaterOldVehicles"));
		return bOldVehicles;
	}

	/** Where a model's file is. */
	FString ModelPath(const FString& Name, bool bOld)
	{
		FString Path = FPaths::ProjectContentDir() / TEXT("Models") / (Name + TEXT(".json"));
		if (bOld && FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Old") / (Name + TEXT(".json"))))
		{
			Path = FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Old") / (Name + TEXT(".json"));
		}
		return Path;
	}

	/** One form (near or far) of a model, made from its file's parsed JSON: null where the file does not give it. Touches
	 * nothing but its arguments, so that it may be run on any thread. */
	TSharedPtr<FRaw> BuildRaw(const TSharedPtr<FJsonObject>& File, bool bFar, bool bTorpedo)
	{
		TSharedPtr<FRaw> Raw;
		const TSharedPtr<FJsonObject>* Part = nullptr;
		const TArray<TSharedPtr<FJsonValue>> *PointList = nullptr, *FacingList = nullptr, *PaintList = nullptr, *TriangleList = nullptr;
		if (File->TryGetObjectField(bFar ? TEXT("far") : TEXT("near"), Part) && (*Part)->TryGetArrayField(TEXT("points"), PointList) && (*Part)->TryGetArrayField(TEXT("facings"), FacingList)
			&& (*Part)->TryGetArrayField(TEXT("paints"), PaintList) && (*Part)->TryGetArrayField(TEXT("triangles"), TriangleList)
			&& PointList->Num() == PaintList->Num() * 3 && FacingList->Num() == PointList->Num() && TriangleList->Num() % 3 == 0)
		{
			Raw = MakeShared<FRaw>();
			for (int32 K = 0; K + 2 < PointList->Num(); K += 3)
			{
				// (the file has x forward and y to the right; the game's vehicles are built nose toward -X with their right hand at -Y)
				Raw->Points.Add(FVector(-(*PointList)[K]->AsNumber(), -(*PointList)[K + 1]->AsNumber(), (*PointList)[K + 2]->AsNumber()));
				Raw->Facings.Add(FVector(-(*FacingList)[K]->AsNumber(), -(*FacingList)[K + 1]->AsNumber(), (*FacingList)[K + 2]->AsNumber()).GetSafeNormal());
			}
			for (const TSharedPtr<FJsonValue>& Value : *PaintList)
			{
				Raw->Paints.Add(static_cast<int32>(Value->AsNumber()));
			}
			const TArray<TSharedPtr<FJsonValue>>* ShadeList = nullptr;
			if ((*Part)->TryGetArrayField(TEXT("shade"), ShadeList) && ShadeList->Num() == PaintList->Num())
			{
				Raw->Worn.Reserve(ShadeList->Num());
				for (const TSharedPtr<FJsonValue>& Value : *ShadeList)
				{
					Raw->Worn.Add(FMath::Clamp(static_cast<float>(Value->AsNumber()), 0.0f, 1.0f));
				}
			}
			// (A model that carries a torpedo or bombs, never both (its "loads"; the aircraft modeller, 20 November
			// 2026): the load it does not fly with is left out, a triangle at a time, so that every point keeps its
			// place for the bay, the airscrews and the marks the air battle finds by point. Bombs unless asked.)
			TSet<int32> Unflown;
			const TArray<TSharedPtr<FJsonValue>> *Loads = nullptr, *PartNames = nullptr, *PartOf = nullptr;
			if (File->TryGetArrayField(TEXT("loads"), Loads) && Loads->Num() >= 2 && File->TryGetArrayField(TEXT("parts"), PartNames)
				&& (*Part)->TryGetArrayField(TEXT("part"), PartOf) && PartOf->Num() == PaintList->Num())
			{
				for (int32 K = 0; K < PartNames->Num(); ++K)
				{
					const TSharedPtr<FJsonObject> Named = (*PartNames)[K]->AsObject();
					FString PartName;
					if (Named.IsValid() && Named->TryGetStringField(TEXT("name"), PartName) && PartName == (bTorpedo ? TEXT("bombs") : TEXT("torpedo")))
					{
						Unflown.Add(K);
					}
				}
				// (and whatever her file's own load clip hides, load.torpedo or load.bombs, each track's part scaled to
				// nothing: the rebuilt Betty's (the aircraft modeller, 23 November 08:53Z) hides her bay's doors with
				// her bombs, her torpedo hanging half out of her belly where they were)
				const TSharedPtr<FJsonObject>* Clips = nullptr;
				const TSharedPtr<FJsonObject>* Load = nullptr;
				const TArray<TSharedPtr<FJsonValue>>* Tracks = nullptr;
				if (File->TryGetObjectField(TEXT("clips"), Clips) && (*Clips)->TryGetObjectField(bTorpedo ? TEXT("load.torpedo") : TEXT("load.bombs"), Load)
					&& (*Load)->TryGetArrayField(TEXT("tracks"), Tracks))
				{
					for (const TSharedPtr<FJsonValue>& Track : *Tracks)
					{
						if (!Track.IsValid() || Track->Type != EJson::Object)
						{
							continue;
						}
						const TSharedPtr<FJsonObject> Each = Track->AsObject();
						const TArray<TSharedPtr<FJsonValue>>* Keys = nullptr;
						double PartAt = -1.0;
						if (!Each.IsValid() || !Each->TryGetNumberField(TEXT("part"), PartAt) || !Each->TryGetArrayField(TEXT("scale"), Keys) || Keys->Num() == 0)
						{
							continue;
						}
						// (its last key's scale: the clip holds where it ends)
						const TArray<TSharedPtr<FJsonValue>>* Last = nullptr;
						if ((*Keys).Last()->TryGetArray(Last) && Last->Num() >= 2 && (*Last)[1]->AsNumber() <= 0.01
							&& PartAt >= 0.0 && static_cast<int32>(PartAt) < PartNames->Num())
						{
							Unflown.Add(static_cast<int32>(PartAt));
						}
					}
				}
			}
			for (int32 K = 0; K + 2 < TriangleList->Num(); K += 3)
			{
				const int32 A = static_cast<int32>((*TriangleList)[K]->AsNumber()), B = static_cast<int32>((*TriangleList)[K + 1]->AsNumber()), C = static_cast<int32>((*TriangleList)[K + 2]->AsNumber());
				if (Unflown.Num() > 0 && PartOf->IsValidIndex(A) && PartOf->IsValidIndex(B) && PartOf->IsValidIndex(C)
					&& Unflown.Contains(static_cast<int32>((*PartOf)[A]->AsNumber())) && Unflown.Contains(static_cast<int32>((*PartOf)[B]->AsNumber()))
					&& Unflown.Contains(static_cast<int32>((*PartOf)[C]->AsNumber())))
				{
					continue;
				}
				Raw->Triangles.Append({ A, B, C });
			}
			const TSharedPtr<FJsonObject>* Marks = nullptr;
			if (File->TryGetObjectField(TEXT("marks"), Marks))
			{
				// (the file has x forward and y to the right; here the nose is toward -X and the right hand at -Y)
				Raw->bMarks = true;
				const TArray<TSharedPtr<FJsonValue>> *CrossAt = nullptr, *NumberAt = nullptr;
				if ((*Marks)->TryGetArrayField(TEXT("cross"), CrossAt) && CrossAt->Num() >= 4)
				{
					Raw->bCross = true;
					Raw->Cross = FVector(-(*CrossAt)[0]->AsNumber(), (*CrossAt)[1]->AsNumber(), (*CrossAt)[2]->AsNumber());
					Raw->CrossSize = (*CrossAt)[3]->AsNumber();
					if (CrossAt->Num() >= 5) { Raw->CrossLean = (*CrossAt)[4]->AsNumber(); }
				}
				if ((*Marks)->TryGetArrayField(TEXT("number"), NumberAt) && NumberAt->Num() >= 4)
				{
					Raw->bNumber = true;
					Raw->Number = FVector(-(*NumberAt)[0]->AsNumber(), (*NumberAt)[1]->AsNumber(), (*NumberAt)[2]->AsNumber());
					Raw->NumberHigh = (*NumberAt)[3]->AsNumber();
					if (NumberAt->Num() >= 5) { Raw->NumberLean = (*NumberAt)[4]->AsNumber(); }
				}
				(*Marks)->TryGetNumberField(TEXT("roof"), Raw->Roof);
			}
			const TSharedPtr<FJsonObject>* Fields = nullptr;
			const TArray<TSharedPtr<FJsonValue>> *FieldListA = nullptr, *FieldListB = nullptr;
			if (File->TryGetObjectField(TEXT("camo"), Fields) && (*Part)->TryGetArrayField(TEXT("camo_a"), FieldListA) && (*Part)->TryGetArrayField(TEXT("camo_b"), FieldListB))
			{
				Raw->bFields = true;
				FString Hexed;
				if ((*Fields)->TryGetStringField(TEXT("a"), Hexed)) { Raw->FieldColourA = FLinearColor(FColor::FromHex(Hexed)); }
				if ((*Fields)->TryGetStringField(TEXT("b"), Hexed)) { Raw->FieldColourB = FLinearColor(FColor::FromHex(Hexed)); }
				if ((*Fields)->TryGetStringField(TEXT("stripe"), Hexed)) { Raw->FieldStripe = FLinearColor(FColor::FromHex(Hexed)); }
				for (const TSharedPtr<FJsonValue>& Value : *FieldListA) { Raw->FieldA.Add(static_cast<int32>(Value->AsNumber())); }
				for (const TSharedPtr<FJsonValue>& Value : *FieldListB) { Raw->FieldB.Add(static_cast<int32>(Value->AsNumber())); }
			}
			FString KindOfModel;
			if (File->TryGetStringField(TEXT("kind"), KindOfModel) && KindOfModel == TEXT("piece"))
			{
				Raw->bPiece = true;
				const TArray<TSharedPtr<FJsonValue>>* ColourList = nullptr;
				if (File->TryGetArrayField(TEXT("colours"), ColourList))
				{
					for (const TSharedPtr<FJsonValue>& Value : *ColourList)
					{
						Raw->PaintColours.Add(FLinearColor(FColor::FromHex(Value->AsString())));
					}
				}
			}
			if (KindOfModel == TEXT("battle-vehicle"))
			{
				Raw->bBattle = true;
				auto Numbers = [&Part](const TCHAR* Field, TArray<int32>& Into)
				{
					const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
					if ((*Part)->TryGetArrayField(Field, List))
					{
						Into.Reserve(List->Num());
						for (const TSharedPtr<FJsonValue>& Value : *List)
						{
							Into.Add(static_cast<int32>(Value->AsNumber()));
						}
					}
				};
				Numbers(TEXT("wear"), Raw->Wear);
				Numbers(TEXT("blend"), Raw->Blend);
				Numbers(TEXT("soot"), Raw->Soot);
				const TArray<TSharedPtr<FJsonValue>> *ColourList = nullptr, *MarkList = nullptr;
				if (File->TryGetArrayField(TEXT("colours"), ColourList))
				{
					for (const TSharedPtr<FJsonValue>& Value : *ColourList)
					{
						Raw->PaintColours.Add(FLinearColor(FColor::FromHex(Value->AsString())));
					}
				}
				if (File->TryGetArrayField(TEXT("marks"), MarkList))
				{
					for (const TSharedPtr<FJsonValue>& Value : *MarkList)
					{
						const TSharedPtr<FJsonObject>* Entry = nullptr;
						const TArray<TSharedPtr<FJsonValue>> *AtList = nullptr, *FacingList2 = nullptr;
						if (Value->TryGetObject(Entry) && (*Entry)->TryGetArrayField(TEXT("at"), AtList) && AtList->Num() >= 3
							&& (*Entry)->TryGetArrayField(TEXT("facing"), FacingList2) && FacingList2->Num() >= 3)
						{
							FRaw::FMark& Mark = Raw->LandMarks.AddDefaulted_GetRef();
							(*Entry)->TryGetStringField(TEXT("tag"), Mark.Tag);
							(*Entry)->TryGetStringField(TEXT("part"), Mark.Part);
							(*Entry)->TryGetNumberField(TEXT("radius"), Mark.Radius);
							// (the file has x forward and y to the right; here the nose is toward -X and the right hand at -Y)
							Mark.At = FVector(-(*AtList)[0]->AsNumber(), -(*AtList)[1]->AsNumber(), (*AtList)[2]->AsNumber());
							Mark.Facing = FVector(-(*FacingList2)[0]->AsNumber(), -(*FacingList2)[1]->AsNumber(), (*FacingList2)[2]->AsNumber());
						}
					}
				}
			}
			if (KindOfModel == TEXT("ship"))
			{
				Raw->bShip = true;
				const TArray<TSharedPtr<FJsonValue>>* ColourList = nullptr;
				if (File->TryGetArrayField(TEXT("colours"), ColourList))
				{
					for (const TSharedPtr<FJsonValue>& Value : *ColourList)
					{
						Raw->PaintColours.Add(FLinearColor(FColor::FromHex(Value->AsString())));
					}
				}
				FString Hexed;
				if (File->TryGetStringField(TEXT("rust"), Hexed))
				{
					Raw->Rust = FLinearColor(FColor::FromHex(Hexed));
				}
				auto Numbers = [&Part](const TCHAR* Field, TArray<int32>& Into)
				{
					const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
					if ((*Part)->TryGetArrayField(Field, List))
					{
						Into.Reserve(List->Num());
						for (const TSharedPtr<FJsonValue>& Value : *List)
						{
							Into.Add(static_cast<int32>(Value->AsNumber()));
						}
					}
				};
				Numbers(TEXT("wear"), Raw->Wear);
				Numbers(TEXT("soot"), Raw->Soot);
				Numbers(TEXT("salt"), Raw->Salt);
				// (each file names its own paints: a sub's 24 and 25 are upper.on and hull.on, a merchant's tarp and crate;
				// the pre-check's list, 23 November)
				static const TSet<FString> Metal = { TEXT("hull"), TEXT("upper"), TEXT("deck"), TEXT("flight"), TEXT("boot"), TEXT("antifoul"), TEXT("steel"),
					TEXT("black"), TEXT("boat"), TEXT("roof"), TEXT("torn"), TEXT("brass"), TEXT("line"), TEXT("red"), TEXT("white"), TEXT("door"), TEXT("seam"),
					TEXT("upper.on"), TEXT("hull.on"), TEXT("helmet"), TEXT("plane") };
				static const TSet<FString> Coat = { TEXT("hull"), TEXT("upper"), TEXT("deck"), TEXT("roof"), TEXT("door"), TEXT("seam"), TEXT("upper.on"), TEXT("hull.on") };
				const TArray<TSharedPtr<FJsonValue>>* NameList = nullptr;
				if (File->TryGetArrayField(TEXT("paint_names"), NameList))
				{
					for (const TSharedPtr<FJsonValue>& Value : *NameList)
					{
						const FString Paint = Value->AsString();
						Raw->ShipMetal.Add(Metal.Contains(Paint));
						Raw->ShipPainted.Add(Coat.Contains(Paint));
						Raw->ShipPlanks.Add(Paint == TEXT("planks"));
					}
				}
			}
			if (KindOfModel == TEXT("aircraft"))
			{
				Raw->bAircraft = true;
				File->TryGetBoolField(TEXT("nation_paint"), Raw->bNationPaint);
				const TArray<TSharedPtr<FJsonValue>> *ColourList = nullptr, *WearList = nullptr, *MarkList = nullptr;
				if (File->TryGetArrayField(TEXT("colours"), ColourList))
				{
					for (const TSharedPtr<FJsonValue>& Value : *ColourList)
					{
						Raw->PaintColours.Add(FLinearColor(FColor::FromHex(Value->AsString())));
					}
				}
				if ((*Part)->TryGetArrayField(TEXT("wear"), WearList))
				{
					for (const TSharedPtr<FJsonValue>& Value : *WearList)
					{
						Raw->Wear.Add(static_cast<int32>(Value->AsNumber()));
					}
				}
				const TArray<TSharedPtr<FJsonValue>> *BlendList = nullptr, *SootList = nullptr;
				if ((*Part)->TryGetArrayField(TEXT("blend"), BlendList))
				{
					for (const TSharedPtr<FJsonValue>& Value : *BlendList)
					{
						Raw->Blend.Add(static_cast<int32>(Value->AsNumber()));
					}
				}
				if ((*Part)->TryGetArrayField(TEXT("soot"), SootList))
				{
					for (const TSharedPtr<FJsonValue>& Value : *SootList)
					{
						Raw->Soot.Add(static_cast<int32>(Value->AsNumber()));
					}
				}
				{
					TArray<FString> GritNames;
					if (File->TryGetStringArrayField(TEXT("paint_names"), GritNames))
					{
						for (const FString& GritName : GritNames)
						{
							Raw->GritRoles.Add(static_cast<uint8>(AirGrit::RoleOf(TCHAR_TO_UTF8(*GritName))));
						}
					}
					else
					{
						for (const std::string& GritName : AirGrit::PlainNames())
						{
							Raw->GritRoles.Add(static_cast<uint8>(AirGrit::RoleOf(GritName.c_str())));
						}
					}
				}
				FString Ink;
				if (File->TryGetStringField(TEXT("number_ink"), Ink))
				{
					Raw->NumberInk = FLinearColor(FColor::FromHex(Ink));
				}
				// (Its paint by date: "schemes", each {"from": "1944-04", "colours": {"upper": "B0B6BA", ...}, "number_ink": ...},
				// its paints named as the file's "paint_names" name them, or where it has none as the plain build's
				// eighteen. A name this model does not paint, such as the battle model's rivets and bands, is passed over.)
				const TArray<TSharedPtr<FJsonValue>>* SchemeList = nullptr;
				if (File->TryGetArrayField(TEXT("schemes"), SchemeList))
				{
					static const TArray<FString> PlainPaints = { TEXT("upper"), TEXT("upper2"), TEXT("under"), TEXT("nose"), TEXT("boss"), TEXT("glass"),
						TEXT("frame"), TEXT("steel"), TEXT("tyre"), TEXT("blade"), TEXT("line"), TEXT("soot"), TEXT("engine"), TEXT("leg"), TEXT("bomb"),
						TEXT("stain"), TEXT("glare"), TEXT("glint") };
					TArray<FString> PaintNames;
					if (!File->TryGetStringArrayField(TEXT("paint_names"), PaintNames))
					{
						PaintNames = PlainPaints;
					}
					for (const TSharedPtr<FJsonValue>& Value : *SchemeList)
					{
						const TSharedPtr<FJsonObject>* Entry = nullptr;
						FString From;
						if (!Value.IsValid() || !Value->TryGetObject(Entry) || !(*Entry)->TryGetStringField(TEXT("from"), From) || SchemeMonth(From) == INDEX_NONE)
						{
							continue;
						}
						FRaw::FScheme& Scheme = Raw->Schemes.AddDefaulted_GetRef();
						Raw->SchemeFrom.Add(SchemeMonth(From));
						const TSharedPtr<FJsonObject>* Named = nullptr;
						if ((*Entry)->TryGetObjectField(TEXT("colours"), Named))
						{
							for (const TPair<FString, TSharedPtr<FJsonValue>>& Each : (*Named)->Values)
							{
								const int32 Index = PaintNames.IndexOfByKey(Each.Key);
								FString Hexed;
								if (Index != INDEX_NONE && Each.Value.IsValid() && Each.Value->TryGetString(Hexed))
								{
									Scheme.Colours.Add(Index, FLinearColor(FColor::FromHex(Hexed)));
								}
							}
						}
						FString SchemeInk;
						if ((*Entry)->TryGetStringField(TEXT("number_ink"), SchemeInk))
						{
							Scheme.bInk = true;
							Scheme.Ink = FLinearColor(FColor::FromHex(SchemeInk));
						}
					}
				}
				Raw->bSchemes = true;
				if (File->TryGetArrayField(TEXT("marks"), MarkList))
				{
					for (const TSharedPtr<FJsonValue>& Value : *MarkList)
					{
						const TSharedPtr<FJsonObject>* Entry = nullptr;
						const TArray<TSharedPtr<FJsonValue>> *AtList = nullptr, *FacingList2 = nullptr;
						if (Value->TryGetObject(Entry) && (*Entry)->TryGetArrayField(TEXT("at"), AtList) && AtList->Num() >= 3
							&& (*Entry)->TryGetArrayField(TEXT("facing"), FacingList2) && FacingList2->Num() >= 3)
						{
							FRaw::FMark& Mark = Raw->PlaneMarks.AddDefaulted_GetRef();
							(*Entry)->TryGetStringField(TEXT("tag"), Mark.Tag);
							(*Entry)->TryGetNumberField(TEXT("radius"), Mark.Radius);
							(*Entry)->TryGetNumberField(TEXT("curve"), Mark.Curve);
							(*Entry)->TryGetBoolField(TEXT("both"), Mark.bBoth);
							const TArray<TSharedPtr<FJsonValue>>* Corners = nullptr;
							if ((*Entry)->TryGetArrayField(TEXT("quad"), Corners) && Corners->Num() == 4)
							{
								for (const TSharedPtr<FJsonValue>& Corner : *Corners)
								{
									const TArray<TSharedPtr<FJsonValue>>* Pair = nullptr;
									if (Corner.IsValid() && Corner->TryGetArray(Pair) && Pair->Num() >= 2)
									{
										// (the file has x forward; here the nose is toward -X)
										Mark.Quad.Add(FVector2D(-(*Pair)[0]->AsNumber(), (*Pair)[1]->AsNumber()));
									}
								}
								if (Mark.Quad.Num() != 4)
								{
									Mark.Quad.Reset();
								}
							}
							const TSharedPtr<FJsonObject>* Striped = nullptr;
							const TArray<TSharedPtr<FJsonValue>>* BandList = nullptr;
							if ((*Entry)->TryGetObjectField(TEXT("bands"), Striped) && (*Striped)->TryGetArrayField(TEXT("bands"), BandList))
							{
								FString Way;
								(*Striped)->TryGetStringField(TEXT("dir"), Way);
								Mark.bBandsUpright = Way != TEXT("h");
								for (const TSharedPtr<FJsonValue>& Band : *BandList)
								{
									FString Hexed;
									if (Band.IsValid() && Band->TryGetString(Hexed))
									{
										Mark.Bands.Add(FLinearColor(FColor::FromHex(Hexed)));
									}
								}
							}
							// (the file has x forward and y to the right; here the nose is toward -X and the right hand at -Y)
							Mark.At = FVector(-(*AtList)[0]->AsNumber(), -(*AtList)[1]->AsNumber(), (*AtList)[2]->AsNumber());
							Mark.Facing = FVector(-(*FacingList2)[0]->AsNumber(), -(*FacingList2)[1]->AsNumber(), (*FacingList2)[2]->AsNumber());
						}
					}
				}
			}
		}
		return Raw;
	}

	template <typename T>
	void HashOne(uint32& Running, const T& Item)
	{
		Running = FCrc::MemCrc32(&Item, sizeof(T), Running);
	}

	template <typename T>
	void HashList(uint32& Running, const TArray<T>& Items)
	{
		HashOne(Running, Items.Num());
		if (Items.Num() > 0)
		{
			Running = FCrc::MemCrc32(Items.GetData(), Items.Num() * sizeof(T), Running);
		}
	}

	void HashMarks(uint32& Running, const TArray<FRaw::FMark>& Marks)
	{
		HashOne(Running, Marks.Num());
		for (const FRaw::FMark& Mark : Marks)
		{
			Running = FCrc::StrCrc32(*Mark.Tag, Running);
			Running = FCrc::StrCrc32(*Mark.Part, Running);
			HashOne(Running, Mark.At);
			HashOne(Running, Mark.Facing);
			HashOne(Running, Mark.Radius);
			HashOne(Running, Mark.Curve);
			HashOne(Running, Mark.bBoth);
			HashList(Running, Mark.Quad);
			HashList(Running, Mark.Bands);
			HashOne(Running, Mark.bBandsUpright);
		}
	}

	/** A number for everything a read model holds, to show that it was read the same on whichever thread (the log's "hash"). */
	uint32 RawHash(const FRaw& R)
	{
		uint32 H = 0;
		HashList(H, R.Points);
		HashList(H, R.Facings);
		HashList(H, R.Paints);
		HashList(H, R.Triangles);
		HashList(H, R.Worn);
		HashList(H, R.Salt);
		HashList(H, R.Wear);
		HashList(H, R.Blend);
		HashList(H, R.Soot);
		HashList(H, R.SchemeFrom);
		HashList(H, R.FieldA);
		HashList(H, R.FieldB);
		HashOne(H, R.bMarks); HashOne(H, R.bCross); HashOne(H, R.bNumber); HashOne(H, R.bAircraft); HashOne(H, R.bNationPaint);
		HashOne(H, R.bShip); HashOne(H, R.bPiece); HashOne(H, R.bFields); HashOne(H, R.bBattle); HashOne(H, R.bSchemes);
		HashOne(H, R.Cross); HashOne(H, R.Number);
		HashOne(H, R.CrossSize); HashOne(H, R.NumberHigh); HashOne(H, R.Roof); HashOne(H, R.CrossLean); HashOne(H, R.NumberLean);
		HashOne(H, R.Rust); HashOne(H, R.NumberInk);
		HashOne(H, R.FieldColourA); HashOne(H, R.FieldColourB); HashOne(H, R.FieldStripe);
		HashList(H, R.PaintColours);
		for (const bool bMetal : R.ShipMetal) { HashOne(H, bMetal); }
		for (const bool bCoat : R.ShipPainted) { HashOne(H, bCoat); }
		for (const bool bPlank : R.ShipPlanks) { HashOne(H, bPlank); }
		HashOne(H, R.Schemes.Num());
		for (const FRaw::FScheme& Scheme : R.Schemes)
		{
			HashOne(H, Scheme.bInk);
			HashOne(H, Scheme.Ink);
			TArray<int32> Keys;
			Scheme.Colours.GetKeys(Keys);
			Keys.Sort();
			for (const int32 Key : Keys)
			{
				HashOne(H, Key);
				HashOne(H, Scheme.Colours.FindChecked(Key));
			}
		}
		HashMarks(H, R.PlaneMarks);
		HashMarks(H, R.LandMarks);
		return H;
	}

	/** A model file read aside: both forms from the one parse. */
	struct FWarmJob
	{
		FString Name;
		TSharedPtr<FRaw> Near, Far;
		uint32 NearHash = 0, FarHash = 0; // (RawHash of each form, taken where the file was read, not on the game thread)
		double Seconds = 0.0;
		std::atomic<bool> bDone{ false };
	};

	/** Reads and parses a model's file, once, and builds the wanted forms (both, by default) from the one parse. Any thread. */
	void ReadModelFile(const FString& Name, bool bOld, bool bTorpedo, FWarmJob& Out, bool bWantNear = true, bool bWantFar = true)
	{
		const double Began = FPlatformTime::Seconds();
		FString Text;
		TSharedPtr<FJsonObject> File;
		if (FFileHelper::LoadFileToString(Text, *ModelPath(Name, bOld)) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), File) && File.IsValid())
		{
			if (bWantNear)
			{
				Out.Near = BuildRaw(File, false, bTorpedo);
				Out.NearHash = Out.Near.IsValid() ? RawHash(*Out.Near) : 0;
			}
			if (bWantFar)
			{
				Out.Far = BuildRaw(File, true, bTorpedo);
				Out.FarHash = Out.Far.IsValid() ? RawHash(*Out.Far) : 0;
			}
		}
		Out.Seconds = FPlatformTime::Seconds() - Began;
	}
