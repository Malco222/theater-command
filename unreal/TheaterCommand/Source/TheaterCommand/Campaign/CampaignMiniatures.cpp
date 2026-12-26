#include "Campaign/CampaignMiniatures.h"
#include "Misc/ScopeExit.h"
#include "Battle/ShipPaintCore.h"
#include "Campaign/CampaignMiniatureParts.h"
#include "Campaign/StreetLife.h"
#include "Campaign/GrandCity.h"
#include "Campaign/MapTowns.h"
#include "Campaign/CampaignUnitTable.h"
#include "Campaign/OwnMachines.h"
#include "Battle/AirHullOwn.h"
#include "Battle/AirLooks.h"
#include "Battle/AirGrit.h"
#include "Battle/ModelText.h"
#include "TheaterCommand.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Campaign/TheaterSpeed.h"
#include "Async/Async.h"
#include "Async/Future.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/Crc.h"
#include "Serialization/JsonSerializer.h"
#include <array>
#include <atomic>
#include <string>
#include <vector>

namespace
{
	const FLinearColor Gunmetal = FLinearColor(FColor::FromHex(TEXT("2A2B2E")));
	const FLinearColor Rubber = FLinearColor(FColor::FromHex(TEXT("1E1D1C")));
	const FLinearColor Skin = FLinearColor(FColor::FromHex(TEXT("C9A27E")));
	const FLinearColor Canvas = FLinearColor(FColor::FromHex(TEXT("8A8261")));
	const FLinearColor Concrete = FLinearColor(FColor::FromHex(TEXT("9A968C")));
	const FLinearColor Stone = FLinearColor(FColor::FromHex(TEXT("7C766B")));
	const FLinearColor SnowCap = FLinearColor(FColor::FromHex(TEXT("EEECE6")));
	const FLinearColor Horsehide = FLinearColor(FColor::FromHex(TEXT("5B4030")));

	/** The colour a figure is moulded in: the nation's, a little deeper so it stands out from its base. */
	FLinearColor Moulded(const FLinearColor& Nation, float Depth = 0.72f)
	{
		return FLinearColor(Nation.R * Depth, Nation.G * Depth, Nation.B * Depth, 1.0f);
	}

	/** A dated paint's first month, "1944-04" as the aircraft modeller writes it, in months from the year 0 as
	 * UnitTable::Month counts them: INDEX_NONE where it is not one. */
	int32 SchemeMonth(const FString& From)
	{
		FString YearText, MonthText;
		if (!From.Split(TEXT("-"), &YearText, &MonthText) || FCString::Atoi(*YearText) <= 0)
		{
			return INDEX_NONE;
		}
		return FCString::Atoi(*YearText) * 12 + FMath::Clamp(FCString::Atoi(*MonthText), 1, 12) - 1;
	}

	/** Which of a model's dated paints stands in the painter's month: 0 for none (the file's own colours stand), else
	 * one more than its place in the list. Of those begun, the latest stands. */
	int32 SchemeStanding(const TArray<int32>& Froms)
	{
		int32 Standing = 0, Since = INDEX_NONE;
		for (int32 K = 0; K < Froms.Num(); ++K)
		{
			if (Froms[K] != INDEX_NONE && Froms[K] <= UnitTable::Month() && Froms[K] >= Since)
			{
				Standing = K + 1;
				Since = Froms[K];
			}
		}
		return Standing;
	}

	/** Each sculpted aircraft's schemes' first months, by its model's name, as Sculpted reads them (none: an empty list). */
	TMap<FString, TArray<int32>>& SchemeMonths()
	{
		static TMap<FString, TArray<int32>> Months;
		return Months;
	}

	// The numbers as the script wrote them, read once: points, which way each faces, its paint, and the triangles.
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
		// (The campaign map's ships, tc.Map.TrueFightSea: which of her parts each point of her plain form belongs to, and what the
		// file calls each part and where it is hung, so that her turrets can be turned. Not in RawHash.)
		TArray<uint8> ShipPart;
		TArray<FString> ShipPartNames;
		TArray<FVector> ShipPartPivots;
		TArray<uint8> ShipCoats; // (and which are the grey of her hull, 1, of her upper works, 2, her planks, 3, and her steel decks, 4: see FMiniatureMesh::bShipCoat)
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

	/**
	 * (Waste, 25 December 2026; tc.Speed.ModelFlat, 0 as it comes.) A model's file is megabytes of JSON and nearly all
	 * of it a dozen long lists of numbers in its two forms: a bomber's six megabytes hold a million and a half. The
	 * engine's reader builds the whole text into a tree, a string on the heap for every one of those numbers, before
	 * BuildRaw takes each out again as a number: a quarter of a second for one bomber on the Mac, 66 ms a file over
	 * the 2,609 reads of its logs of 23 and 24 December, under every start, every battle's opening black and the
	 * first opening of the BUILD screen.
	 *
	 *   0  as before: the whole text built into a tree, and every list read out of the tree.
	 *   1  the long lists (FlatLists below) are lifted straight out of the text as numbers (Battle/ModelText), and the
	 *      engine's reader is given the rest of the text with [] where they stood, a few score kilobytes. BuildRaw
	 *      reads everything else from that tree as it always did. A file that cannot surely be read so (see
	 *      ModelText::LiftLists) is read as at 0. The built model's lists are also made at their final size in one
	 *      piece, where the engine's growing left up to three eighths of spare room in a read model.
	 *   2  the proof, never the price: every file is read both ways, the old way's model is the one used, and the log
	 *      says for each file whether the short way made the very same model (RawHash of both forms).
	 *
	 * Read on the game's thread wherever a file's read is begun, and handed to ReadModelFile as bOld is.
	 */
	TAutoConsoleVariable<int32> CVarModelFlat(
		TEXT("tc.Speed.ModelFlat"), 0,
		TEXT("0 (as it comes): a model's file (the JSON of Content/Models) is built whole into the engine's tree before its numbers are read out of it. 1: its long lists of numbers (points, facings, paints, triangles and the like) are read straight out of the text, and only the rest is built into a tree; the same model. 2: every file is read both ways and the log says whether they agree; slower, a check only."),
		ECVF_Default);

	/** tc.Speed.ModelFlat, on the game's thread. */
	int32 ModelFlat()
	{
		return CVarModelFlat.GetValueOnGameThread();
	}

	/**
	 * tc.Speed.DeckPlanes (26 December 2026). A battleship or a cruiser on the campaign map has one aircraft on her
	 * catapult and a carrier four on her deck, and each was asked for as the cards ask for one: in its finest form, some
	 * 28,000 to 45,000 triangles, for a thing at most 50 dots long on the Mac's whole screen from the lowest the eye goes.
	 * They were 28,000 to 32,000 of a battleship's 36,000 to 44,000 triangles and nine in ten of a carrier's 129,000 to
	 * 157,000, and most of what a fleet costs to make and to keep.
	 */
	TAutoConsoleVariable<int32> CVarDeckPlanes(
		TEXT("tc.Speed.DeckPlanes"), 0,
		TEXT("0 (as it comes): the aircraft on the decks of the campaign map's ships are built in the cards' fine form, as before. 1: in the form of the map's own air fleets and airfields, about a seventh of the triangles; a fleet is then about a quarter as heavy to draw, to make and to keep. The ships themselves are the same. Read as a fleet's ships are made, and as a ship is lost at sea: give it before the war is opened. Off until the Mac has timed and pictured it."),
		ECVF_Default);

	/** The lists of a form that tc.Speed.ModelFlat lifts out of the text. BuildRaw reads each of these through
	 * NumbersOf and never from the tree itself, where with the switch on it would find them empty
	 * (tests/waste-model-flat.test.ts holds it to that). A list not named here is read from the tree as ever. */
	const char* const FlatLists[] = { "points", "facings", "paints", "triangles", "shade", "part", "camo_a", "camo_b", "wear", "blend", "soot", "salt" };

	/** One of a form's long lists of numbers, wherever they are: in the tree, or lifted out of the text. */
	struct FNumberList
	{
		const TArray<TSharedPtr<FJsonValue>>* Tree = nullptr;
		const std::vector<double>* Flat = nullptr;
		int32 Num() const { return Flat != nullptr ? static_cast<int32>(Flat->size()) : Tree->Num(); }
		double operator[](int32 K) const { return Flat != nullptr ? (*Flat)[static_cast<size_t>(K)] : (*Tree)[K]->AsNumber(); }
		bool IsValidIndex(int32 K) const { return K >= 0 && K < Num(); }
	};

	/** The form's list of that name: false where the form has no such array, as TryGetArrayField says. Lifted is the
	 * form's lifted lists, or null where the whole text was built into the tree. */
	bool NumbersOf(const TSharedPtr<FJsonObject>& Part, const std::vector<ModelText::Numbers>* Lifted, const TCHAR* Field, FNumberList& Out)
	{
		Out = FNumberList();
		if (!Part->TryGetArrayField(Field, Out.Tree))
		{
			return false;
		}
		if (Lifted != nullptr)
		{
			for (const ModelText::Numbers& Each : *Lifted)
			{
				size_t K = 0;
				while (K < Each.Name.size() && Field[K] != 0 && Field[K] == static_cast<TCHAR>(Each.Name[K]))
				{
					++K;
				}
				if (K == Each.Name.size() && Field[K] == 0)
				{
					Out.Flat = &Each.Values;
					break;
				}
			}
		}
		return true;
	}

	/** One form (near or far) of a model, made from its file's parsed JSON: null where the file does not give it. Touches
	 * nothing but its arguments, so that it may be run on any thread. Lifted: the form's lists that were lifted out of
	 * the text (tc.Speed.ModelFlat), null where the tree holds them all. */
	TSharedPtr<FRaw> BuildRaw(const TSharedPtr<FJsonObject>& File, bool bFar, bool bTorpedo, const std::vector<ModelText::Numbers>* Lifted = nullptr)
	{
		TSharedPtr<FRaw> Raw;
		const TSharedPtr<FJsonObject>* Part = nullptr;
		FNumberList PointList, FacingList, PaintList, TriangleList;
		if (File->TryGetObjectField(bFar ? TEXT("far") : TEXT("near"), Part) && NumbersOf(*Part, Lifted, TEXT("points"), PointList) && NumbersOf(*Part, Lifted, TEXT("facings"), FacingList)
			&& NumbersOf(*Part, Lifted, TEXT("paints"), PaintList) && NumbersOf(*Part, Lifted, TEXT("triangles"), TriangleList)
			&& PointList.Num() == PaintList.Num() * 3 && FacingList.Num() == PointList.Num() && TriangleList.Num() % 3 == 0)
		{
			Raw = MakeShared<FRaw>();
			if (Lifted != nullptr)
			{
				// (the short way: each list at its final size in one piece, with no spare room left in the read model)
				Raw->Points.Reserve(PaintList.Num());
				Raw->Facings.Reserve(PaintList.Num());
				Raw->Paints.Reserve(PaintList.Num());
				Raw->Triangles.Reserve(TriangleList.Num());
			}
			for (int32 K = 0; K + 2 < PointList.Num(); K += 3)
			{
				// (the file has x forward and y to the right; the game's vehicles are built nose toward -X with their right hand at -Y)
				Raw->Points.Add(FVector(-PointList[K], -PointList[K + 1], PointList[K + 2]));
				Raw->Facings.Add(FVector(-FacingList[K], -FacingList[K + 1], FacingList[K + 2]).GetSafeNormal());
			}
			for (int32 K = 0; K < PaintList.Num(); ++K)
			{
				Raw->Paints.Add(static_cast<int32>(PaintList[K]));
			}
			FNumberList ShadeList;
			if (NumbersOf(*Part, Lifted, TEXT("shade"), ShadeList) && ShadeList.Num() == PaintList.Num())
			{
				Raw->Worn.Reserve(ShadeList.Num());
				for (int32 K = 0; K < ShadeList.Num(); ++K)
				{
					Raw->Worn.Add(FMath::Clamp(static_cast<float>(ShadeList[K]), 0.0f, 1.0f));
				}
			}
			// (A model that carries a torpedo or bombs, never both (its "loads"; the aircraft modeller, 20 November
			// 2026): the load it does not fly with is left out, a triangle at a time, so that every point keeps its
			// place for the bay, the airscrews and the marks the air battle finds by point. Bombs unless asked.)
			TSet<int32> Unflown;
			const TArray<TSharedPtr<FJsonValue>> *Loads = nullptr, *PartNames = nullptr;
			FNumberList PartOf;
			if (File->TryGetArrayField(TEXT("loads"), Loads) && Loads->Num() >= 2 && File->TryGetArrayField(TEXT("parts"), PartNames)
				&& NumbersOf(*Part, Lifted, TEXT("part"), PartOf) && PartOf.Num() == PaintList.Num())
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
			for (int32 K = 0; K + 2 < TriangleList.Num(); K += 3)
			{
				const int32 A = static_cast<int32>(TriangleList[K]), B = static_cast<int32>(TriangleList[K + 1]), C = static_cast<int32>(TriangleList[K + 2]);
				if (Unflown.Num() > 0 && PartOf.IsValidIndex(A) && PartOf.IsValidIndex(B) && PartOf.IsValidIndex(C)
					&& Unflown.Contains(static_cast<int32>(PartOf[A])) && Unflown.Contains(static_cast<int32>(PartOf[B]))
					&& Unflown.Contains(static_cast<int32>(PartOf[C])))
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
			FNumberList FieldListA, FieldListB;
			if (File->TryGetObjectField(TEXT("camo"), Fields) && NumbersOf(*Part, Lifted, TEXT("camo_a"), FieldListA) && NumbersOf(*Part, Lifted, TEXT("camo_b"), FieldListB))
			{
				Raw->bFields = true;
				FString Hexed;
				if ((*Fields)->TryGetStringField(TEXT("a"), Hexed)) { Raw->FieldColourA = FLinearColor(FColor::FromHex(Hexed)); }
				if ((*Fields)->TryGetStringField(TEXT("b"), Hexed)) { Raw->FieldColourB = FLinearColor(FColor::FromHex(Hexed)); }
				if ((*Fields)->TryGetStringField(TEXT("stripe"), Hexed)) { Raw->FieldStripe = FLinearColor(FColor::FromHex(Hexed)); }
				if (Lifted != nullptr)
				{
					Raw->FieldA.Reserve(FieldListA.Num());
					Raw->FieldB.Reserve(FieldListB.Num());
				}
				for (int32 K = 0; K < FieldListA.Num(); ++K) { Raw->FieldA.Add(static_cast<int32>(FieldListA[K])); }
				for (int32 K = 0; K < FieldListB.Num(); ++K) { Raw->FieldB.Add(static_cast<int32>(FieldListB[K])); }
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
				auto Numbers = [&Part, Lifted](const TCHAR* Field, TArray<int32>& Into)
				{
					FNumberList List;
					if (NumbersOf(*Part, Lifted, Field, List))
					{
						Into.Reserve(List.Num());
						for (int32 At = 0; At < List.Num(); ++At)
						{
							Into.Add(static_cast<int32>(List[At]));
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
				auto Numbers = [&Part, Lifted](const TCHAR* Field, TArray<int32>& Into)
				{
					FNumberList List;
					if (NumbersOf(*Part, Lifted, Field, List))
					{
						Into.Reserve(List.Num());
						for (int32 At = 0; At < List.Num(); ++At)
						{
							Into.Add(static_cast<int32>(List[At]));
						}
					}
				};
				Numbers(TEXT("wear"), Raw->Wear);
				Numbers(TEXT("soot"), Raw->Soot);
				Numbers(TEXT("salt"), Raw->Salt);
				const TArray<TSharedPtr<FJsonValue>>* HungList = nullptr;
				FNumberList OfPart;
				if (bFar && File->TryGetArrayField(TEXT("parts"), HungList) && HungList->Num() < 256 && NumbersOf(*Part, Lifted, TEXT("part"), OfPart) && OfPart.Num() == PaintList.Num())
				{
					for (const TSharedPtr<FJsonValue>& Value : *HungList)
					{
						const TSharedPtr<FJsonObject> Hung = Value.IsValid() ? Value->AsObject() : nullptr;
						const TArray<TSharedPtr<FJsonValue>>* Pivot = nullptr;
						const bool bHung = Hung.IsValid() && Hung->TryGetArrayField(TEXT("pivot"), Pivot) && Pivot->Num() >= 3;
						Raw->ShipPartNames.AddDefaulted();
						if (Hung.IsValid()) { Hung->TryGetStringField(TEXT("name"), Raw->ShipPartNames.Last()); }
						Raw->ShipPartPivots.Add(bHung ? FVector(-(*Pivot)[0]->AsNumber(), -(*Pivot)[1]->AsNumber(), (*Pivot)[2]->AsNumber()) : FVector::ZeroVector);
					}
					Raw->ShipPart.Reserve(OfPart.Num());
					for (int32 At = 0; At < OfPart.Num(); ++At)
					{
						Raw->ShipPart.Add(static_cast<uint8>(FMath::Clamp(static_cast<int32>(OfPart[At]), 0, 255)));
					}
				}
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
						Raw->ShipCoats.Add(Paint == TEXT("hull") || Paint == TEXT("hull.on") || Paint == TEXT("seam") ? 1
							: Paint == TEXT("upper") || Paint == TEXT("upper.on") || Paint == TEXT("roof") || Paint == TEXT("door") ? 2
							: Paint == TEXT("planks") ? 3 : Paint == TEXT("deck") || Paint == TEXT("flight") ? 4 : 0);
					}
				}
			}
			if (KindOfModel == TEXT("aircraft"))
			{
				Raw->bAircraft = true;
				File->TryGetBoolField(TEXT("nation_paint"), Raw->bNationPaint);
				const TArray<TSharedPtr<FJsonValue>> *ColourList = nullptr, *MarkList = nullptr;
				if (File->TryGetArrayField(TEXT("colours"), ColourList))
				{
					for (const TSharedPtr<FJsonValue>& Value : *ColourList)
					{
						Raw->PaintColours.Add(FLinearColor(FColor::FromHex(Value->AsString())));
					}
				}
				// (a point's wear, blend and soot: with the short way each list at its final size in one piece)
				auto Whole = [&Part, Lifted](const TCHAR* Field, TArray<int32>& Into)
				{
					FNumberList List;
					if (NumbersOf(*Part, Lifted, Field, List))
					{
						if (Lifted != nullptr)
						{
							Into.Reserve(List.Num());
						}
						for (int32 At = 0; At < List.Num(); ++At)
						{
							Into.Add(static_cast<int32>(List[At]));
						}
					}
				};
				Whole(TEXT("wear"), Raw->Wear);
				Whole(TEXT("blend"), Raw->Blend);
				Whole(TEXT("soot"), Raw->Soot);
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

	/** The wanted forms of a parsed file, each with its hash. Lifted: what was lifted out of the text, or null. */
	void BuildForms(const TSharedPtr<FJsonObject>& File, const ModelText::Lifted* Lifted, bool bTorpedo, FWarmJob& Out, bool bWantNear, bool bWantFar)
	{
		if (bWantNear)
		{
			Out.Near = BuildRaw(File, false, bTorpedo, Lifted != nullptr ? &Lifted->Of[0] : nullptr);
			Out.NearHash = Out.Near.IsValid() ? RawHash(*Out.Near) : 0;
		}
		if (bWantFar)
		{
			Out.Far = BuildRaw(File, true, bTorpedo, Lifted != nullptr ? &Lifted->Of[1] : nullptr);
			Out.FarHash = Out.Far.IsValid() ? RawHash(*Out.Far) : 0;
		}
	}

	/** (tc.Speed.ModelFlat.) A model's file read the short way: its long lists lifted out of its bytes as numbers, and
	 * the rest of its text built into the engine's tree. False, and nothing said, wherever that is not certain or the
	 * file is not there or not JSON: the caller then reads it whole, as before, and says of it what was always said.
	 * Touches nothing but its arguments. Any thread. */
	bool ReadFlat(const FString& Path, TSharedPtr<FJsonObject>& OutFile, ModelText::Lifted& OutLifted)
	{
		static const char* const Forms[] = { "near", "far" }; // (BuildForms takes them in this order)
		std::string Plain;
		{
			TArray<uint8> Bytes;
			if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent) || Bytes.Num() == 0)
			{
				return false;
			}
			Plain.assign(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num()));
		}
		if (!ModelText::LiftLists(Plain, Forms, 2, FlatLists, sizeof(FlatLists) / sizeof(FlatLists[0]), OutLifted))
		{
			return false;
		}
		std::string().swap(Plain); // (the bytes are done with: only the lifted numbers and the rest are held from here)
		// (the rest is plain ASCII with no nought in it, LiftLists saw to that: the very letters the whole file's read gives)
		const FString Rest(UTF8_TO_TCHAR(OutLifted.Rest.c_str()));
		std::string().swap(OutLifted.Rest);
		return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Rest), OutFile) && OutFile.IsValid();
	}

	/** Reads and parses a model's file, once, and builds the wanted forms (both, by default) from the one parse. Any
	 * thread. Flat: tc.Speed.ModelFlat as the game's thread read it. */
	void ReadModelFile(const FString& Name, bool bOld, bool bTorpedo, int32 Flat, FWarmJob& Out, bool bWantNear = true, bool bWantFar = true)
	{
		const double Began = FPlatformTime::Seconds();
		const FString Path = ModelPath(Name, bOld);
		bool bShort = false;
		if (Flat == 1)
		{
			TSharedPtr<FJsonObject> File;
			ModelText::Lifted Lifted;
			if (ReadFlat(Path, File, Lifted))
			{
				BuildForms(File, &Lifted, bTorpedo, Out, bWantNear, bWantFar);
				bShort = true;
			}
		}
		if (!bShort)
		{
			FString Text;
			TSharedPtr<FJsonObject> File;
			if (FFileHelper::LoadFileToString(Text, *Path) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), File) && File.IsValid())
			{
				BuildForms(File, nullptr, bTorpedo, Out, bWantNear, bWantFar);
			}
		}
		Out.Seconds = FPlatformTime::Seconds() - Began;
		if (Flat == 2)
		{
			// (the proof: the same file once more, the short way, and both forms' hashes held against the old way's.
			// Its time is not the read's: Out.Seconds is the old way's alone.)
			const double TwinBegan = FPlatformTime::Seconds();
			FWarmJob Twin;
			TSharedPtr<FJsonObject> File;
			ModelText::Lifted Lifted;
			const bool bRead = ReadFlat(Path, File, Lifted);
			const int32 Lists = bRead ? static_cast<int32>(Lifted.Of[0].size() + Lifted.Of[1].size()) : 0;
			const int32 Lifts = bRead ? static_cast<int32>(Lifted.Count) : 0;
			if (bRead)
			{
				BuildForms(File, &Lifted, bTorpedo, Twin, bWantNear, bWantFar);
			}
			const double TwinSeconds = FPlatformTime::Seconds() - TwinBegan;
			if (!bRead)
			{
				if (Out.Near.IsValid() || Out.Far.IsValid())
				{
					UE_LOG(LogTheater, Display, TEXT("Speed: model %s is not read the short way (tc.Speed.ModelFlat): it would be read whole, as before"), *Name);
				}
			}
			else if (Twin.Near.IsValid() != Out.Near.IsValid() || Twin.Far.IsValid() != Out.Far.IsValid() || Twin.NearHash != Out.NearHash || Twin.FarHash != Out.FarHash)
			{
				UE_LOG(LogTheater, Warning, TEXT("Speed: model %s reads DIFFERENTLY the short way (tc.Speed.ModelFlat): near hash %08x against %08x, far %08x against %08x"),
					*Name, Twin.NearHash, Out.NearHash, Twin.FarHash, Out.FarHash);
			}
			else
			{
				UE_LOG(LogTheater, Display, TEXT("Speed: model %s reads the same the short way (tc.Speed.ModelFlat): %d numbers in %d lists lifted, whole %.1f ms, short %.1f ms"),
					*Name, Lifts, Lists, Out.Seconds * 1000.0, TwinSeconds * 1000.0);
			}
		}
	}

	/** Puts a file's wanted forms in the table of read models, as Sculpted would have, and logs each as it always has. Game thread. */
	void InstallRaw(const FString& Name, bool bTorpedo, const FWarmJob& Job, bool bWantNear = true, bool bWantFar = true)
	{
		for (const bool bFar : { false, true })
		{
			if (bFar ? !bWantFar : !bWantNear)
			{
				continue; // (this form was not built: left for the worker, or for the frame that asks for it)
			}
			const TSharedPtr<FRaw>& Raw = bFar ? Job.Far : Job.Near;
			const FString Which = Name + (bFar ? TEXT("|far") : TEXT("|near")) + (bTorpedo ? TEXT("|torpedo") : TEXT(""));
			if (Read.Contains(Which))
			{
				continue;
			}
			Read.Add(Which, Raw);
			if (Raw.IsValid())
			{
				if (Raw->bSchemes)
				{
					SchemeMonths().Add(Name, Raw->SchemeFrom);
				}
				InstalledBytes += static_cast<int64>(Raw->Points.Num()) * 72 + static_cast<int64>(Raw->Triangles.Num()) * 4 + static_cast<int64>(Raw->Paints.Num()) * 16;
				UE_LOG(LogTheater, Log, TEXT("Sculpted model %s read: %d points, %d triangles"), *Which, Raw->Points.Num(), Raw->Triangles.Num() / 3);
				UE_LOG(LogTheater, Log, TEXT("Sculpted model %s hash %08x"), *Which, bFar ? Job.FarHash : Job.NearHash);
			}
		}
	}

	// (tc.Speed.ModelWarm: the files still to read, by the name of the model, the one being read, and the thread's future.
	// Game thread only; the worker is given a job of its own and writes nothing else.)
	TArray<FString> WarmQueue; // (the files a nation's pieces could ask for in the year, and the year after: read first)
	TArray<FString> WarmLate; // (every other file: read last, and only while the read models hold less than tc.Speed.ModelWarmMB)
	TSet<FString> WarmAsked;
	TSharedPtr<FWarmJob, ESPMode::ThreadSafe> WarmRunning;
	TFuture<void> WarmFuture;
	int32 WarmSkipped = 0;
	bool bWarmAll = false;
	bool bWarmSea = false; // (tc.Speed.ModelWarmSea: the carrier aircraft a sea battle can show are queued, once)

	/** Waits for the file in flight, if there is one, and puts what it read in the table. Game thread. */
	void AdoptWarm()
	{
		if (!WarmRunning.IsValid())
		{
			return;
		}
		if (WarmFuture.IsValid())
		{
			WarmFuture.Wait(); // (at once where the job says it is done)
		}
		const TSharedPtr<FWarmJob, ESPMode::ThreadSafe> Done = WarmRunning;
		WarmRunning.Reset();
		WarmFuture = TFuture<void>();
		InstallRaw(Done->Name, false, *Done);
		UE_LOG(LogTheater, Display, TEXT("Speed: model %s read aside in %.0f ms"), *Done->Name, Done->Seconds * 1000.0);
	}

	// (ReadTogether: the files read at once for a scene about to build them, by the model's name and its load, each with the
	// future its thread fulfils. The map is the game thread's; a thread writes only the job it was given.)
	struct FTogether
	{
		FWarmJob Job;
		TPromise<void> Promise;
		TFuture<void> Done;
	};
	TMap<FString, TSharedPtr<FTogether, ESPMode::ThreadSafe>> Together;

	FString TogetherKey(const FString& Name, bool bTorpedo)
	{
		return Name + (bTorpedo ? TEXT("|torpedo") : TEXT(""));
	}

	/** Puts one of those in the table, waiting for it where it is still being read; nothing where it is not among them. Game thread. */
	void AdoptTogether(const FString& Name, bool bTorpedo)
	{
		TSharedPtr<FTogether, ESPMode::ThreadSafe> One;
		if (!Together.RemoveAndCopyValue(TogetherKey(Name, bTorpedo), One) || !One.IsValid())
		{
			return;
		}
		const double Asked = FPlatformTime::Seconds();
		One->Done.Wait();
		InstallRaw(Name, bTorpedo, One->Job);
		UE_LOG(LogTheater, Display, TEXT("Speed: model %s read aside in %.0f ms, with others; waited for %.0f ms"), *Name, One->Job.Seconds * 1000.0, (FPlatformTime::Seconds() - Asked) * 1000.0);
	}

	/** Reads these on threads of their own, both forms of each or the plain one alone. Each says of itself when it is done. Game thread. */
	void ReadOnThreads(const TArray<TSharedPtr<FTogether, ESPMode::ThreadSafe>>& Jobs, bool bTorpedo, bool bWantNear)
	{
		// (a file is 0.1 to 0.3 s of one thread on the Mac: half its cores at most, and four. Under the frame's own threads, and
		// over the painters of the scene, since the frame that builds the models waits for these)
		const int32 Hands = FMath::Min(Jobs.Num(), FMath::Clamp(FPlatformMisc::NumberOfCores() / 2, 1, 4));
		const bool bOld = OldVehiclesFlag(); // (read here, on the game thread, for the workers)
		const int32 Flat = ModelFlat(); // (and so tc.Speed.ModelFlat)
		const TSharedRef<std::atomic<int32>, ESPMode::ThreadSafe> Next = MakeShared<std::atomic<int32>, ESPMode::ThreadSafe>(0);
		for (int32 Hand = 0; Hand < Hands; ++Hand)
		{
			AsyncThread([Jobs, Next, bOld, Flat, bTorpedo, bWantNear]()
			{
				for (int32 K = Next->fetch_add(1); K < Jobs.Num(); K = Next->fetch_add(1))
				{
					ReadModelFile(Jobs[K]->Job.Name, bOld, bTorpedo, Flat, Jobs[K]->Job, bWantNear);
					Jobs[K]->Promise.SetValue();
				}
			}, 8 * 1024 * 1024, TPri_BelowNormal);
		}
	}

	using FPlacing = MiniatureParts::FPlacing;
}

int32 FMiniatureMesh::Add(const FVector& Position, const FVector& Normal, const FColor& Colour)
{
	Vertices.Add(Position);
	Normals.Add(Normal);
	if (DustTop > DustFoot && Position.Z < DustTop)
	{
		// The dust of the road: thickest at the ground, gone by the height it is told to stop at.
		const float Much = FMath::Clamp(static_cast<float>((DustTop - Position.Z) / (DustTop - DustFoot)), 0.0f, 1.0f) * DustAmount;
		Colors.Add(FColor(
			static_cast<uint8>(FMath::Lerp(static_cast<float>(Colour.R), static_cast<float>(Dust.R), Much)),
			static_cast<uint8>(FMath::Lerp(static_cast<float>(Colour.G), static_cast<float>(Dust.G), Much)),
			static_cast<uint8>(FMath::Lerp(static_cast<float>(Colour.B), static_cast<float>(Dust.B), Much)), Finish));
	}
	else
	{
		Colors.Add(FColor(Colour.R, Colour.G, Colour.B, Finish));
	}
	if (bTrim)
	{
		// (plain stone, until whoever builds the face says better)
		Trim.Add(FVector2D((Position.X + Position.Y) / (TheaterMapTowns::Spans * TrimUnit), TheaterMapTowns::DownAt(TheaterMapTowns::EStrip::Stone, 0.4)));
	}
	return Vertices.Num() - 1;
}

// ---- (release 2, tc.Map.TrueTowns: Campaign/MapTowns.h)
void FMiniatureMesh::TrimQuad(int32 First, const FVector& Normal, const FColor& Colour)
{
	namespace Sheet = TheaterMapTowns;
	using Sheet::EStrip;
	const FVector A = Vertices[First], B = Vertices[First + 1], C = Vertices[First + 2];
	const double Long = (B - A).Size() / TrimUnit, Deep = (C - B).Size() / TrimUnit; // in house-units
	const FVector Middle = (A + C) * 0.5;
	// (which house of the sheet's row this one is: by where it stands, to about a tenth of a house)
	const uint32 Place = static_cast<uint32>(FMath::FloorToInt32(Middle.X / (0.1 * TrimUnit))) * 73856093u ^ static_cast<uint32>(FMath::FloorToInt32(Middle.Y / (0.1 * TrimUnit))) * 19349663u;
	const double Start = Sheet::Throw(Place, 3u), Up = FMath::Abs(Normal.Z);
	EStrip Strip = EStrip::Stone;
	double Left = Start, Right = Start + Long / Sheet::Spans, Top = 0.0, Foot = 1.0; // along the sheet, and down its strip
	bool bAlongIsLong = true;
	if (Up > 0.94)
	{
		// Flat: a street, a lawn, or a roof one can walk on. Its longer side lies along the sheet.
		bAlongIsLong = Long >= Deep;
		const double Over = FMath::Min(Long, Deep), Run = FMath::Max(Long, Deep);
		Right = Start + Run / Sheet::Spans;
		if (TrimAs == ETrim::Paving || TrimAs == ETrim::Garden)
		{
			Strip = TrimAs == ETrim::Paving ? EStrip::Paving : EStrip::Garden;
		}
		else if (TrimAs == ETrim::Stone)
		{
			Foot = FMath::Clamp(Over / 0.4, 0.1, 1.0);
		}
		else if (Over > 0.28)
		{
			Strip = EStrip::Flat;
			const double Share = FMath::Min(1.0, Over / 0.75);
			Top = (1.0 - Share) * Sheet::Throw(Place, 5u);
			Foot = Top + Share;
		}
	}
	else if (TrimAs == ETrim::Paving || TrimAs == ETrim::Garden || TrimAs == ETrim::Stone)
	{
		Foot = FMath::Clamp(Deep / 0.4, 0.1, 1.0);
	}
	else if (Up > 0.2)
	{
		// Pitched: the ridge at the strip's top, the eaves at its foot. Red is tile, anything else slate.
		if (Long > 0.24 && Deep > 0.12)
		{
			Strip = Colour.R > Colour.B + Colour.B / 4 ? EStrip::Tiles : EStrip::Slates;
		}
	}
	else if (Long > 0.24 && Deep > 0.2)
	{
		// A wall: as many whole windows side by side as it has room for, and a row of them for each storey.
		const int32 Across = FMath::Max(1, FMath::RoundToInt32(Long / (Sheet::Spans / Sheet::Bays)));
		Left = static_cast<double>(FMath::FloorToInt32(Start * Sheet::Bays)) / Sheet::Bays;
		Right = Left + static_cast<double>(Across) / Sheet::Bays;
		if (TrimAs == ETrim::Works)
		{
			Strip = EStrip::Works;
		}
		else if (Deep > 0.64)
		{
			Strip = EStrip::Grand;
			Top = 1.0 - static_cast<double>(FMath::Clamp(FMath::RoundToInt32(Deep / 0.2), 3, Sheet::GrandStoreys)) / Sheet::GrandStoreys;
		}
		else
		{
			Strip = EStrip::House;
			Top = 1.0 - static_cast<double>(FMath::Clamp(FMath::RoundToInt32(Deep / 0.165), 1, Sheet::HouseStoreys)) / Sheet::HouseStoreys;
		}
	}
	else
	{
		Foot = FMath::Clamp(Deep / 0.4, 0.1, 1.0);
	}
	const double Upper = Sheet::DownAt(Strip, Top), Lower = Sheet::DownAt(Strip, Foot);
	// (a face's first two points are its lower edge, its last two the upper)
	Trim[First] = FVector2D(Left, Lower);
	Trim[First + 1] = bAlongIsLong ? FVector2D(Right, Lower) : FVector2D(Left, Upper);
	Trim[First + 2] = FVector2D(Right, Upper);
	Trim[First + 3] = bAlongIsLong ? FVector2D(Left, Upper) : FVector2D(Right, Lower);
}

FLinearColor FMiniatureMesh::Weathered(const FLinearColor& Colour, const FVector& Where, uint32 Which) const
{
	if (!bTrim)
	{
		return Colour;
	}
	const uint32 Place = static_cast<uint32>(FMath::FloorToInt32(Where.X / (0.1 * TrimUnit))) * 73856093u ^ static_cast<uint32>(FMath::FloorToInt32(Where.Y / (0.1 * TrimUnit))) * 19349663u;
	const float Soot = TheaterMapTowns::Throw(Place, Which * 4u + 11u), Grey = TheaterMapTowns::Throw(Place, Which * 4u + 12u), Warm = 0.10f * (TheaterMapTowns::Throw(Place, Which * 4u + 13u) - 0.5f);
	const float Light = 0.3f * Colour.R + 0.59f * Colour.G + 0.11f * Colour.B;
	// (a pale roof lies open to the sky and takes the dust: the flat white roofs of a hot country would be the brightest things on the map)
	const float Lain = Which == 1u ? 1.0f / (1.0f + 2.0f * FMath::Max(0.0f, Light - 0.24f)) : 1.0f;
	const float Much = (Which == 1u ? 0.30f : 0.22f) + 0.30f * Grey, Left = (0.58f + 0.42f * Soot) * Lain;
	return FLinearColor(FMath::Lerp(Colour.R, Light, Much) * Left * (1.0f + Warm), FMath::Lerp(Colour.G, Light, Much) * Left, FMath::Lerp(Colour.B, Light, Much) * Left * (1.0f - Warm), Colour.A);
}

FLinearColor FMiniatureMesh::Sooted(const FLinearColor& Clean, float Left) const
{
	return bTrim ? FMath::Lerp(Clean, FLinearColor(0.30f, 0.28f, 0.25f), 0.25f) * Left : Clean;
}
// ---- (end release 2)

void FMiniatureMesh::Face(int32 A, int32 B, int32 C, const FVector& Outward)
{
	// The engine draws the side of a triangle whose corners run one way round; put them that way round for the side that faces out.
	const FVector Facing = (Vertices[B] - Vertices[C]) ^ (Vertices[A] - Vertices[C]);
	if ((Facing | Outward) >= 0.0)
	{
		Triangles.Append({ A, B, C });
	}
	else
	{
		Triangles.Append({ A, C, B });
	}
}

void FMiniatureMesh::Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Outward, const FColor& Colour)
{
	const FVector Normal = Outward.GetSafeNormal();
	const int32 IA = Add(A, Normal, Colour), IB = Add(B, Normal, Colour), IC = Add(C, Normal, Colour), ID = Add(D, Normal, Colour);
	Face(IA, IB, IC, Normal);
	Face(IA, IC, ID, Normal);
	if (bTrim)
	{
		TrimQuad(IA, Normal, Colour);
	}
}

void FMiniatureMesh::Box(const FVector& Center, const FVector& Size, const FLinearColor& Colour, double Turn, double Tip)
{
	const FQuat Rotation = FQuat(FRotator(Tip, Turn, 0.0));
	const FVector X = Rotation.RotateVector(FVector(Size.X * 0.5, 0.0, 0.0));
	const FVector Y = Rotation.RotateVector(FVector(0.0, Size.Y * 0.5, 0.0));
	const FVector Z = Rotation.RotateVector(FVector(0.0, 0.0, Size.Z * 0.5));
	const FColor Paint = Colour.ToFColor(true);
	Quad(Center + X - Y - Z, Center + X + Y - Z, Center + X + Y + Z, Center + X - Y + Z, X, Paint);
	Quad(Center - X - Y - Z, Center - X + Y - Z, Center - X + Y + Z, Center - X - Y + Z, -X, Paint);
	Quad(Center - X + Y - Z, Center + X + Y - Z, Center + X + Y + Z, Center - X + Y + Z, Y, Paint);
	Quad(Center - X - Y - Z, Center + X - Y - Z, Center + X - Y + Z, Center - X - Y + Z, -Y, Paint);
	Quad(Center - X - Y + Z, Center + X - Y + Z, Center + X + Y + Z, Center - X + Y + Z, Z, Paint);
	Quad(Center - X - Y - Z, Center + X - Y - Z, Center + X + Y - Z, Center - X + Y - Z, -Z, Paint);
}

void FMiniatureMesh::Rod(const FVector& From, const FVector& To, double Radius, const FLinearColor& Colour, int32 Sides)
{
	const FVector Axis = (To - From).GetSafeNormal();
	FVector Side, Other;
	Axis.FindBestAxisVectors(Side, Other);
	const FColor Paint = Colour.ToFColor(true);
	TArray<int32> Foot, Top;
	for (int32 K = 0; K <= Sides; ++K)
	{
		const double Angle = UE_DOUBLE_TWO_PI * K / Sides;
		const FVector Out = Side * FMath::Cos(Angle) + Other * FMath::Sin(Angle);
		Foot.Add(Add(From + Out * Radius, Out, Paint));
		Top.Add(Add(To + Out * Radius, Out, Paint));
	}
	for (int32 K = 0; K < Sides; ++K)
	{
		Face(Foot[K], Foot[K + 1], Top[K], Normals[Foot[K]]);
		Face(Foot[K + 1], Top[K + 1], Top[K], Normals[Foot[K]]);
	}
	// The two ends.
	for (int32 End = 0; End < 2; ++End)
	{
		const FVector At = End ? To : From, Out = End ? Axis : -Axis;
		const int32 Middle = Add(At, Out, Paint);
		int32 Previous = INDEX_NONE;
		for (int32 K = 0; K <= Sides; ++K)
		{
			const double Angle = UE_DOUBLE_TWO_PI * K / Sides;
			const int32 Rim = Add(At + (Side * FMath::Cos(Angle) + Other * FMath::Sin(Angle)) * Radius, Out, Paint);
			if (Previous != INDEX_NONE)
			{
				Face(Middle, Previous, Rim, Out);
			}
			Previous = Rim;
		}
	}
}

void FMiniatureMesh::Limb(const FVector& From, const FVector& To, double FromRadius, double ToRadius, const FLinearColor& Colour, int32 Sides, bool bEnds)
{
	const FVector Axis = (To - From).GetSafeNormal();
	FVector Side, Other;
	Axis.FindBestAxisVectors(Side, Other);
	const FColor Paint = Colour.ToFColor(true);
	const double Lean = (FromRadius - ToRadius) / FMath::Max((To - From).Size(), 1.0e-6);
	TArray<int32> Foot, Top;
	for (int32 K = 0; K <= Sides; ++K)
	{
		const double Angle = UE_DOUBLE_TWO_PI * K / Sides;
		const FVector Out = Side * FMath::Cos(Angle) + Other * FMath::Sin(Angle);
		const FVector Normal = (Out + Axis * Lean).GetSafeNormal();
		Foot.Add(Add(From + Out * FromRadius, Normal, Paint));
		Top.Add(Add(To + Out * ToRadius, Normal, Paint));
	}
	for (int32 K = 0; K < Sides; ++K)
	{
		Face(Foot[K], Foot[K + 1], Top[K], Normals[Foot[K]]);
		Face(Foot[K + 1], Top[K + 1], Top[K], Normals[Foot[K]]);
	}
	if (bEnds)
	{
		Disc(From, -Axis, FromRadius, Colour, Sides);
		Disc(To, Axis, ToRadius, Colour, Sides);
	}
}

void FMiniatureMesh::Pillar(const FVector& Base, double FootRadius, double TopRadius, double Height, const FLinearColor& Colour, int32 Sides)
{
	const FColor Paint = Colour.ToFColor(true);
	const double Lean = (FootRadius - TopRadius) / FMath::Max(Height, 1.0e-3);
	TArray<int32> Foot, Top;
	for (int32 K = 0; K <= Sides; ++K)
	{
		const double Angle = UE_DOUBLE_TWO_PI * K / Sides;
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
		const FVector Normal = (Out + FVector(0.0, 0.0, Lean)).GetSafeNormal();
		Foot.Add(Add(Base + Out * FootRadius, Normal, Paint));
		Top.Add(Add(Base + Out * TopRadius + FVector(0.0, 0.0, Height), Normal, Paint));
	}
	if (bTrim)
	{
		// (round it runs the sheet's plain stone, from its foot to its top)
		const double Start = (Base.X + Base.Y) / (TheaterMapTowns::Spans * TrimUnit), Round = UE_DOUBLE_TWO_PI * FootRadius / (TheaterMapTowns::Spans * TrimUnit);
		for (int32 K = 0; K <= Sides; ++K)
		{
			Trim[Foot[K]] = FVector2D(Start + Round * K / Sides, TheaterMapTowns::DownAt(TheaterMapTowns::EStrip::Stone, 1.0));
			Trim[Top[K]] = FVector2D(Start + Round * K / Sides, TheaterMapTowns::DownAt(TheaterMapTowns::EStrip::Stone, 0.0));
		}
	}
	for (int32 K = 0; K < Sides; ++K)
	{
		Face(Foot[K], Foot[K + 1], Top[K], Normals[Foot[K]]);
		Face(Foot[K + 1], Top[K + 1], Top[K], Normals[Foot[K]]);
	}
	if (TopRadius > 1.0e-3)
	{
		const int32 Middle = Add(Base + FVector(0.0, 0.0, Height), FVector::UpVector, Paint);
		int32 Previous = INDEX_NONE;
		for (int32 K = 0; K <= Sides; ++K)
		{
			const double Angle = UE_DOUBLE_TWO_PI * K / Sides;
			const int32 Rim = Add(Base + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * TopRadius + FVector(0.0, 0.0, Height), FVector::UpVector, Paint);
			if (Previous != INDEX_NONE)
			{
				Face(Middle, Previous, Rim, FVector::UpVector);
			}
			Previous = Rim;
		}
	}
}

void FMiniatureMesh::Ball(const FVector& Center, const FVector& Size, const FLinearColor& Colour, int32 Rings, int32 Sides)
{
	const FColor Paint = Colour.ToFColor(true);
	const FVector Half = Size * 0.5;
	const int32 First = Vertices.Num();
	for (int32 R = 0; R <= Rings; ++R)
	{
		const double Polar = UE_DOUBLE_PI * R / Rings;
		for (int32 K = 0; K <= Sides; ++K)
		{
			const double Angle = UE_DOUBLE_TWO_PI * K / Sides;
			const FVector Out(FMath::Sin(Polar) * FMath::Cos(Angle), FMath::Sin(Polar) * FMath::Sin(Angle), FMath::Cos(Polar));
			// On an egg the surface leans more where it is squashed.
			const FVector Normal = FVector(Out.X / Half.X, Out.Y / Half.Y, Out.Z / Half.Z).GetSafeNormal();
			Add(Center + Out * Half, Normal, Paint);
			if (bTrim)
			{
				const TheaterMapTowns::EStrip Strip = TrimAs == ETrim::Leaf ? TheaterMapTowns::EStrip::Leaf : TheaterMapTowns::EStrip::Stone;
				Trim.Last() = FVector2D((Center.X + Center.Y + UE_DOUBLE_TWO_PI * Half.X * K / Sides) / (TheaterMapTowns::Spans * TrimUnit), TheaterMapTowns::DownAt(Strip, static_cast<double>(R) / Rings));
			}
		}
	}
	for (int32 R = 0; R < Rings; ++R)
	{
		for (int32 K = 0; K < Sides; ++K)
		{
			const int32 A = First + R * (Sides + 1) + K, B = A + 1, C = A + Sides + 1, D = C + 1;
			const FVector Out = Normals[R == 0 ? C : A];
			if (R > 0)
			{
				Face(A, B, C, Out);
			}
			if (R < Rings - 1)
			{
				Face(B, D, C, Out);
			}
		}
	}
}

// ---------------------------------------------------------------------------- shapes for real vehicles

void FMiniatureMesh::Profile(const FVector& Where, double Scale, double Turn, const TArray<FVector2D>& SideOutline, double Right0, double Right1, const FLinearColor& Colour)
{
	const FPlacing P(Where, Scale, Turn);
	const FColor Paint = Colour.ToFColor(true);
	const int32 Count = SideOutline.Num();
	FVector2D Middle = FVector2D::ZeroVector;
	for (const FVector2D& Point : SideOutline)
	{
		Middle += Point / Count;
	}
	const FVector Across = (P.At(0.0, 1.0, 0.0) - P.At(0.0, 0.0, 0.0)).GetSafeNormal();
	// The two flat sides, each a fan round its middle; then the skin between them.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Right = Side ? Right1 : Right0;
		const FVector Out = Side ? Across : -Across;
		const int32 Centre = Add(P.At(Middle.X, Right, Middle.Y), Out, Paint);
		TArray<int32> Rim;
		for (const FVector2D& Point : SideOutline)
		{
			Rim.Add(Add(P.At(Point.X, Right, Point.Y), Out, Paint));
		}
		for (int32 K = 0; K < Count; ++K)
		{
			Face(Centre, Rim[K], Rim[(K + 1) % Count], Out);
		}
	}
	const FVector Heart = P.At(Middle.X, (Right0 + Right1) * 0.5, Middle.Y);
	for (int32 K = 0; K < Count; ++K)
	{
		const FVector2D A = SideOutline[K], B = SideOutline[(K + 1) % Count];
		const FVector A0 = P.At(A.X, Right0, A.Y), A1 = P.At(A.X, Right1, A.Y), B0 = P.At(B.X, Right0, B.Y), B1 = P.At(B.X, Right1, B.Y);
		FVector Out = ((B0 - A0) ^ (A1 - A0)).GetSafeNormal();
		if ((Out | ((A0 + B1) * 0.5 - Heart)) < 0.0)
		{
			Out = -Out;
		}
		Quad(A0, B0, B1, A1, Out, Paint);
	}
}

void FMiniatureMesh::Loft(const FVector& Where, double Scale, double Turn, const TArray<FVector2D>& Foot, double FootHeight, const TArray<FVector2D>& Head, double HeadHeight, const FLinearColor& Colour)
{
	const FPlacing P(Where, Scale, Turn);
	const FColor Paint = Colour.ToFColor(true);
	const int32 Count = FMath::Min(Foot.Num(), Head.Num());
	FVector2D FootMiddle = FVector2D::ZeroVector, HeadMiddle = FVector2D::ZeroVector;
	for (int32 K = 0; K < Count; ++K)
	{
		FootMiddle += Foot[K] / Count;
		HeadMiddle += Head[K] / Count;
	}
	const FVector Heart = P.At((FootMiddle.X + HeadMiddle.X) * 0.5, (FootMiddle.Y + HeadMiddle.Y) * 0.5, (FootHeight + HeadHeight) * 0.5);
	// The roof (and the floor, which is seldom seen), then the sides.
	for (int32 Layer = 0; Layer < 2; ++Layer)
	{
		const TArray<FVector2D>& Plan = Layer ? Head : Foot;
		const FVector2D Middle = Layer ? HeadMiddle : FootMiddle;
		const double Height = Layer ? HeadHeight : FootHeight;
		const FVector Out = Layer ? FVector::UpVector : -FVector::UpVector;
		const int32 Centre = Add(P.At(Middle.X, Middle.Y, Height), Out, Paint);
		TArray<int32> Rim;
		for (int32 K = 0; K < Count; ++K)
		{
			Rim.Add(Add(P.At(Plan[K].X, Plan[K].Y, Height), Out, Paint));
		}
		for (int32 K = 0; K < Count; ++K)
		{
			Face(Centre, Rim[K], Rim[(K + 1) % Count], Out);
		}
	}
	for (int32 K = 0; K < Count; ++K)
	{
		const int32 N = (K + 1) % Count;
		const FVector A0 = P.At(Foot[K].X, Foot[K].Y, FootHeight), B0 = P.At(Foot[N].X, Foot[N].Y, FootHeight);
		const FVector A1 = P.At(Head[K].X, Head[K].Y, HeadHeight), B1 = P.At(Head[N].X, Head[N].Y, HeadHeight);
		FVector Out = ((B0 - A0) ^ (A1 - A0)).GetSafeNormal();
		if ((Out | ((A0 + B1) * 0.5 - Heart)) < 0.0)
		{
			Out = -Out;
		}
		Quad(A0, B0, B1, A1, Out, Paint);
	}
}

void FMiniatureMesh::Stack(const FVector& Where, double Scale, double Turn, const TArray<TArray<FVector2D>>& Plans, const TArray<double>& Heights, const FLinearColor& Colour, bool bSmooth)
{
	const FPlacing P(Where, Scale, Turn);
	const FColor Paint = Colour.ToFColor(true);
	const int32 Layers = FMath::Min(Plans.Num(), Heights.Num());
	if (Layers < 2)
	{
		return;
	}
	const int32 Count = Plans[0].Num();
	TArray<FVector2D> Middles;
	for (int32 L = 0; L < Layers; ++L)
	{
		FVector2D Middle = FVector2D::ZeroVector;
		for (const FVector2D& Point : Plans[L])
		{
			Middle += Point / Count;
		}
		Middles.Add(Middle);
	}
	// The floor and the roof.
	for (int32 End = 0; End < 2; ++End)
	{
		const int32 L = End ? Layers - 1 : 0;
		const FVector Out = End ? FVector::UpVector : -FVector::UpVector;
		const int32 Centre = Add(P.At(Middles[L].X, Middles[L].Y, Heights[L]), Out, Paint);
		TArray<int32> Rim;
		for (int32 K = 0; K < Count; ++K)
		{
			Rim.Add(Add(P.At(Plans[L][K].X, Plans[L][K].Y, Heights[L]), Out, Paint));
		}
		for (int32 K = 0; K < Count; ++K)
		{
			Face(Centre, Rim[K], Rim[(K + 1) % Count], Out);
		}
	}
	if (!bSmooth)
	{
		// Flat plates, each with its own edge: welded armour.
		for (int32 L = 0; L + 1 < Layers; ++L)
		{
			const FVector Heart = P.At((Middles[L].X + Middles[L + 1].X) * 0.5, (Middles[L].Y + Middles[L + 1].Y) * 0.5, (Heights[L] + Heights[L + 1]) * 0.5);
			for (int32 K = 0; K < Count; ++K)
			{
				const int32 N = (K + 1) % Count;
				const FVector A0 = P.At(Plans[L][K].X, Plans[L][K].Y, Heights[L]), B0 = P.At(Plans[L][N].X, Plans[L][N].Y, Heights[L]);
				const FVector A1 = P.At(Plans[L + 1][K].X, Plans[L + 1][K].Y, Heights[L + 1]), B1 = P.At(Plans[L + 1][N].X, Plans[L + 1][N].Y, Heights[L + 1]);
				FVector Out = ((B0 - A0) ^ (A1 - A0)).GetSafeNormal();
				if ((Out | ((A0 + B1) * 0.5 - Heart)) < 0.0)
				{
					Out = -Out;
				}
				Quad(A0, B0, B1, A1, Out, Paint);
			}
		}
		return;
	}
	// One rounded skin, lit as a curve: cast armour.
	TArray<int32> Shell;
	for (int32 L = 0; L < Layers; ++L)
	{
		const int32 Lower = FMath::Max(L - 1, 0), Upper = FMath::Min(L + 1, Layers - 1);
		const double Rise = Heights[Upper] - Heights[Lower];
		for (int32 K = 0; K < Count; ++K)
		{
			const FVector2D Here = Plans[L][K];
			const FVector2D Along = (Plans[L][(K + 1) % Count] - Plans[L][(K + Count - 1) % Count]).GetSafeNormal();
			FVector2D Out(Along.Y, -Along.X);
			if ((Out | (Here - Middles[L])) < 0.0)
			{
				Out = -Out;
			}
			const double Spread = (Plans[Upper][K] - Middles[Upper]).Size() - (Plans[Lower][K] - Middles[Lower]).Size();
			Shell.Add(Add(P.At(Here.X, Here.Y, Heights[L]), P.Toward(Out.X * Rise, Out.Y * Rise, -Spread), Paint));
		}
	}
	for (int32 L = 0; L + 1 < Layers; ++L)
	{
		for (int32 K = 0; K < Count; ++K)
		{
			const int32 A = Shell[L * Count + K], B = Shell[L * Count + (K + 1) % Count], C = Shell[(L + 1) * Count + K], D = Shell[(L + 1) * Count + (K + 1) % Count];
			const FVector Out = Normals[A] + Normals[D];
			Face(A, B, C, Out);
			Face(B, D, C, Out);
		}
	}
}

void FMiniatureMesh::Disc(const FVector& Center, const FVector& Facing, double Radius, const FLinearColor& Colour, int32 Sides)
{
	const FVector Out = Facing.GetSafeNormal();
	FVector Side, Other;
	Out.FindBestAxisVectors(Side, Other);
	const FColor Paint = Colour.ToFColor(true);
	const int32 Middle = Add(Center, Out, Paint);
	int32 Previous = INDEX_NONE;
	for (int32 K = 0; K <= Sides; ++K)
	{
		const double Angle = UE_DOUBLE_TWO_PI * K / Sides;
		const int32 Rim = Add(Center + (Side * FMath::Cos(Angle) + Other * FMath::Sin(Angle)) * Radius, Out, Paint);
		if (Previous != INDEX_NONE)
		{
			Face(Middle, Previous, Rim, Out);
		}
		Previous = Rim;
	}
}

void FMiniatureMesh::Marking(const FVector& Where, double Radius, const FString& Tag, const FVector& Facing, double Curve, bool bMirror)
{
	// Drawn lying flat, then stood up against the surface: its top toward the sky (or toward the front, on a roof).
	FMiniatureMesh Flat;
	Flat.bMarkInDisc = bMarkInDisc;
	Flat.WingMarking(FVector::ZeroVector, Radius, Tag, 0.0);
	const FVector Out = Facing.GetSafeNormal();
	// On a wall its top is toward the sky; on a roof or a wing (or under one) its top is toward the front.
	const FVector Skyward = FMath::Abs(Out.Z) > 0.8 ? FVector(-1.0, 0.0, 0.0) : FVector::UpVector;
	const FVector Top = (Skyward - Out * (Skyward | Out)).GetSafeNormal();
	// (bMirror lays it the other way round: a fin flash on the far side of a fin, whose red must still lead)
	const FVector Side = (Top ^ Out) * (bMirror ? -1.0 : 1.0);
	const int32 First = Vertices.Num();
	for (int32 K = 0; K < Flat.Vertices.Num(); ++K)
	{
		const FVector V = Flat.Vertices[K], N = Flat.Normals[K];
		if (Curve > 0.0)
		{
			// Bent round a barrel whose axis runs along the marking's width: up the marking is round the barrel.
			const double Angle = -V.X / Curve;
			const FVector Outward = Out * FMath::Cos(Angle) + Top * FMath::Sin(Angle);
			Vertices.Add(Where - Out * Curve + Outward * (Curve + V.Z) + Side * V.Y);
			Normals.Add(Outward);
		}
		else
		{
			Vertices.Add(Where + Top * -V.X + Side * V.Y + Out * V.Z);
			Normals.Add((Top * -N.X + Side * N.Y + Out * N.Z).GetSafeNormal());
		}
		Colors.Add(Flat.Colors[K]);
	}
	for (int32 K = 0; K + 2 < Flat.Triangles.Num(); K += 3)
	{
		// (turned the other way round, a triangle faces the other way: its corners are taken in the other order)
		Triangles.Append({ First + Flat.Triangles[K], First + Flat.Triangles[K + (bMirror ? 2 : 1)], First + Flat.Triangles[K + (bMirror ? 1 : 2)] });
	}
}

void FMiniatureMesh::MarkWear(bool bAll, double Roof)
{
	if (Vertices.Num() == 0)
	{
		return;
	}
	const FBox Bounds(Vertices);
	const double Long = FMath::Max(Bounds.GetSize().X, 0.01), HalfWide = FMath::Max(FMath::Max(FMath::Abs(Bounds.Min.Y), FMath::Abs(Bounds.Max.Y)), 0.01), High = FMath::Max(Roof > 0.0 ? Roof : Bounds.Max.Z, 0.01);
	for (int32 K = 0; K < Vertices.Num(); ++K)
	{
		if (!bAll && Colors[K].A != 128)
		{
			continue;
		}
		const FVector& V = Vertices[K];
		// The nose (the vehicle faces -X), the track guards, and what lies flat near the top: hatches and roof edges.
		const double Nose = 0.9 * FMath::SmoothStep(0.6, 0.95, (Bounds.Max.X - V.X) / Long);
		const double Guard = FMath::Abs(V.Y) > 0.74 * HalfWide && V.Z > 0.34 * High && V.Z < 0.58 * High ? 0.8 : 0.0;
		const double Hatch = Normals[K].Z > 0.6 && V.Z > 0.7 * High ? 0.75 : 0.0;
		Colors[K].A = static_cast<uint8>(128.0 - 100.0 * FMath::Max3(Nose, Guard, Hatch));
	}
}

void FMiniatureMesh::Numerals(const FVector& Where, double High, int32 Number, const FVector& Facing)
{
	// Each figure is made of up to seven strokes, as a signwriter blocks figures in: a top, a middle, a bottom and
	// four uprights. Laid out flat, then stood against the surface as a marking is. (Seen from outside, the flat
	// sheet's +Y runs to the reader's right and its -X is up.)
	static const uint8 Strokes[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F }; // bits: a top, b upper right, c lower right, d bottom, e lower left, f upper left, g middle
	const FString Text = FString::FromInt(FMath::Abs(Number));
	const double Wide = High * 0.56, Gap = High * 0.2, Thick = High * 0.15, All = Text.Len() * Wide + (Text.Len() - 1) * Gap;
	const FColor White = FLinearColor(FColor::FromHex(TEXT("F2F0E8"))).ToFColor(true);
	FMiniatureMesh Flat;
	auto Stroke = [&](double X0, double Y0, double X1, double Y1)
	{
		// (a rectangle from (X0, Y0) to (X1, Y1) in the figure's own measure: x to the reader's right, y up)
		auto At = [&](double X, double Y) { return FVector(-(Y - High * 0.5), X - All * 0.5, High * 0.02); };
		Flat.Quad(At(X0, Y0), At(X1, Y0), At(X1, Y1), At(X0, Y1), FVector::UpVector, White);
	};
	for (int32 K = 0; K < Text.Len(); ++K)
	{
		const int32 Digit = FMath::Clamp(static_cast<int32>(Text[K] - TEXT('0')), 0, 9);
		const uint8 Bits = Strokes[Digit];
		const double X = K * (Wide + Gap), Mid = High * 0.5;
		if (Bits & 0x01) { Stroke(X, High - Thick, X + Wide, High); }
		if (Bits & 0x02) { Stroke(X + Wide - Thick, Mid, X + Wide, High); }
		if (Bits & 0x04) { Stroke(X + Wide - Thick, 0.0, X + Wide, Mid); }
		if (Bits & 0x08) { Stroke(X, 0.0, X + Wide, Thick); }
		if (Bits & 0x10) { Stroke(X, 0.0, X + Thick, Mid); }
		if (Bits & 0x20) { Stroke(X, Mid, X + Thick, High); }
		if (Bits & 0x40) { Stroke(X, Mid - Thick * 0.5, X + Wide, Mid + Thick * 0.5); }
	}
	const FVector Out = Facing.GetSafeNormal();
	const FVector Skyward = FMath::Abs(Out.Z) > 0.8 ? FVector(-1.0, 0.0, 0.0) : FVector::UpVector;
	const FVector Top = (Skyward - Out * (Skyward | Out)).GetSafeNormal();
	// (to the reader's right, for one who stands outside and faces the surface: the other way round every figure
	// is read in a mirror, and a 7 leading a number is taken for a Greek gamma)
	const FVector Side = Out ^ Top;
	const int32 First = Vertices.Num();
	for (int32 K = 0; K < Flat.Vertices.Num(); ++K)
	{
		const FVector V = Flat.Vertices[K];
		Vertices.Add(Where + Top * -V.X + Side * V.Y + Out * V.Z);
		Normals.Add(Out);
		Colors.Add(Flat.Colors[K]);
	}
	// (each stroke is drawn to be seen from either side, since which way round it lies depends on the surface)
	for (int32 K = 0; K + 2 < Flat.Triangles.Num(); K += 3)
	{
		Triangles.Append({ First + Flat.Triangles[K], First + Flat.Triangles[K + 1], First + Flat.Triangles[K + 2], First + Flat.Triangles[K], First + Flat.Triangles[K + 2], First + Flat.Triangles[K + 1] });
	}
}

void FMiniatureMesh::PaintedNumerals(const FVector& Where, double High, int32 Number, const FVector& Facing, const FLinearColor& Ink)
{
	// (The art director's round 21: the box figures of a tank's stencil did not read on an aircraft, where a 2 and a
	// 12 were taken for marks. These are a signwriter's figures, round where a figure is round: each is one or two
	// strokes of the brush, drawn as lines and arcs in a box 0.6 wide and 1 high and laid as a ribbon of even width.)
	const FString Text = FString::FromInt(FMath::Abs(Number));
	const double Wide = 0.6, Gap = 0.2, Thick = 0.075, All = Text.Len() * Wide + (Text.Len() - 1) * Gap;
	const FColor Paint = Ink.ToFColor(true);
	FMiniatureMesh Flat;
	auto Ribbon = [&](const TArray<FVector2D>& Path, double X)
	{
		// (a point of a figure, in the sheet's own measure: the reader's right is +Y, up is -X)
		auto At = [&](const FVector2D& P) { return FVector(-(P.Y - 0.5) * High, (X + P.X - All * 0.5) * High, High * 0.02); };
		TArray<FVector> Left, Right;
		for (int32 K = 0; K < Path.Num(); ++K)
		{
			const FVector2D Along = (Path[FMath::Min(K + 1, Path.Num() - 1)] - Path[FMath::Max(K - 1, 0)]).GetSafeNormal();
			const FVector2D Across(-Along.Y, Along.X);
			Left.Add(At(Path[K] + Across * Thick));
			Right.Add(At(Path[K] - Across * Thick));
		}
		for (int32 K = 0; K + 1 < Path.Num(); ++K)
		{
			Flat.Quad(Left[K], Right[K], Right[K + 1], Left[K + 1], FVector::UpVector, Paint);
		}
	};
	auto Arc = [](TArray<FVector2D>& Path, double CX, double CY, double RX, double RY, double From, double To)
	{
		const int32 Steps = FMath::Max(4, FMath::CeilToInt32(FMath::Abs(To - From) / 18.0));
		for (int32 K = 0; K <= Steps; ++K)
		{
			const double A = FMath::DegreesToRadians(FMath::Lerp(From, To, static_cast<double>(K) / Steps));
			Path.Add(FVector2D(CX + FMath::Cos(A) * RX, CY + FMath::Sin(A) * RY));
		}
	};
	for (int32 K = 0; K < Text.Len(); ++K)
	{
		const double X = K * (Wide + Gap);
		TArray<FVector2D> One, Two;
		switch (FMath::Clamp(static_cast<int32>(Text[K] - TEXT('0')), 0, 9))
		{
		case 0: Arc(One, 0.3, 0.5, 0.24, 0.43, 0.0, 360.0); break;
		case 1: One = { FVector2D(0.14, 0.76), FVector2D(0.34, 0.93), FVector2D(0.34, 0.07) }; break;
		case 2: Arc(One, 0.3, 0.7, 0.23, 0.23, 165.0, -45.0); One.Add(FVector2D(0.07, 0.07)); One.Add(FVector2D(0.55, 0.07)); break;
		case 3: Arc(One, 0.28, 0.72, 0.22, 0.21, 150.0, -90.0); Arc(Two, 0.28, 0.29, 0.25, 0.22, 90.0, -150.0); break;
		case 4: One = { FVector2D(0.43, 0.07), FVector2D(0.43, 0.93), FVector2D(0.05, 0.34), FVector2D(0.57, 0.34) }; break;
		case 5: One = { FVector2D(0.52, 0.93), FVector2D(0.14, 0.93), FVector2D(0.1, 0.56) }; Arc(One, 0.28, 0.33, 0.26, 0.26, 120.0, -150.0); break;
		case 6: Arc(One, 0.6, 0.31, 0.54, 0.64, 100.0, 180.0); Arc(Two, 0.3, 0.31, 0.24, 0.24, 180.0, -180.0); break;
		case 7: One = { FVector2D(0.06, 0.93), FVector2D(0.55, 0.93), FVector2D(0.24, 0.07) }; break;
		case 8: Arc(One, 0.3, 0.72, 0.2, 0.21, 0.0, 360.0); Arc(Two, 0.3, 0.29, 0.24, 0.22, 0.0, 360.0); break;
		default: Arc(One, 0.3, 0.69, 0.24, 0.24, 0.0, 360.0); Arc(Two, 0.0, 0.69, 0.54, 0.64, 0.0, -80.0); break;
		}
		Ribbon(One, X);
		if (Two.Num() > 1)
		{
			Ribbon(Two, X);
		}
	}
	const FVector Out = Facing.GetSafeNormal();
	const FVector Skyward = FMath::Abs(Out.Z) > 0.8 ? FVector(-1.0, 0.0, 0.0) : FVector::UpVector;
	const FVector Top = (Skyward - Out * (Skyward | Out)).GetSafeNormal();
	const FVector Side = Out ^ Top; // (to the reader's right, for one who stands outside and faces the surface)
	const int32 First = Vertices.Num();
	for (int32 K = 0; K < Flat.Vertices.Num(); ++K)
	{
		const FVector V = Flat.Vertices[K];
		Vertices.Add(Where + Top * -V.X + Side * V.Y + Out * V.Z);
		Normals.Add(Out);
		Colors.Add(Flat.Colors[K]);
	}
	for (int32 K = 0; K + 2 < Flat.Triangles.Num(); K += 3)
	{
		Triangles.Append({ First + Flat.Triangles[K], First + Flat.Triangles[K + 1], First + Flat.Triangles[K + 2], First + Flat.Triangles[K], First + Flat.Triangles[K + 2], First + Flat.Triangles[K + 1] });
	}
	Numbers.Add(FNumberAt{ First, Vertices.Num(), Where, Out, High });
}

bool FMiniatureMesh::bTrialTank = false;
bool FMiniatureMesh::bCodeBuilt = false;
bool FMiniatureMesh::bOldPieces = false;
bool FMiniatureMesh::bTorpedoLoad = false;
bool FMiniatureMesh::bDecksPlain = false;
bool FMiniatureMesh::bShipCoat = false;
FLinearColor FMiniatureMesh::ShipHullBy = FLinearColor::White;
FLinearColor FMiniatureMesh::ShipUpperBy = FLinearColor::White;
FLinearColor FMiniatureMesh::ShipPlanksAs = FLinearColor::White;
FLinearColor FMiniatureMesh::ShipDeckAs = FLinearColor::White;
bool FMiniatureMesh::bMarkFit = false;
bool FMiniatureMesh::bGroupTriangle = false;
bool FMiniatureMesh::bPlaneShade = false;
float FMiniatureMesh::PlaneShadeBy = 1.0f;
ShipPaintCore::Options FMiniatureMesh::ShipPaint;
bool FMiniatureMesh::bPlaneGrit = false;
double FMiniatureMesh::PlaneGritBy[5] = { 1.0, 1.0, 1.0, 1.0, 1.0 };
int32 FMiniatureMesh::PlaneGritOwn = 0;

bool FMiniatureMesh::DecksWanted()
{
	return CVarDeckPlanes.GetValueOnGameThread() != 0;
}

int32 FMiniatureMesh::SchemeOf(const FString& Name)
{
	FString Kind = Name, Whose;
	Name.Split(TEXT(":"), &Kind, &Whose);
	if (!SchemeMonths().Contains(Kind))
	{
		// (not read yet: read and painted in its far form, as the air battle's first look at a model reads it)
		FMiniatureMesh Probe;
		Probe.Sculpted(Kind, Whose, FVector::ZeroVector, 1.0, 0.0, true);
	}
	const TArray<int32>* Froms = SchemeMonths().Find(Kind);
	// (one look for the whole war: no scheme by the month, as Sculpted paints it)
	return Froms && !UnitTable::OneLook() ? SchemeStanding(*Froms) : 0;
}

namespace
{
	/** (Sweden's marks by date, where her own crowned mark is worn (close to: an air battle, the parade): under the wings
	 * and on the fuselage only before December 1944; with one look, the last of them, upper wings too. The map keeps its
	 * upper marks, the only ones seen from above there. hhogman.se, Swedish markings: Go 248/1940, A65/1944.) */
	bool SwedenUnderOnly(const FString& Tag, bool bAircraft)
	{
		return bAircraft && Tag == TEXT("SWE") && UnitTable::CloseMarks() && !UnitTable::OneLook() && UnitTable::Month() < 1944 * 12 + 11;
	}

	/** The row flyMarkFit's skin: a sculpted model's own points, faces and facings (metres, its frame), brought in once. */
	struct FMarkSkin
	{
		bool bMade = false;
		std::vector<AirLooks::Vec3> Points, Facings;
		std::vector<int> Triangles;
	};

	/** (the row flyMarkFit) The mark Fresh laid from its point First on, flat through Middle facing Facing, laid onto the
	 * curve of the model's own skin under it (AirLooks::Drape): each point moved along the facing only, so the mark keeps
	 * its size and shape seen square on. */
	void DrapeMark(FMiniatureMesh& Fresh, int32 First, const FVector& Middle, const FVector& Facing, double Radius, const FRaw& Raw, FMarkSkin& MarkSkin)
	{
		if (First >= Fresh.Vertices.Num())
		{
			return;
		}
		if (!MarkSkin.bMade)
		{
			MarkSkin.bMade = true;
			MarkSkin.Points.reserve(static_cast<size_t>(Raw.Points.Num()));
			MarkSkin.Facings.reserve(static_cast<size_t>(Raw.Facings.Num()));
			for (const FVector& P : Raw.Points)
			{
				MarkSkin.Points.push_back({ P.X, P.Y, P.Z });
			}
			for (const FVector& F : Raw.Facings)
			{
				MarkSkin.Facings.push_back({ F.X, F.Y, F.Z });
			}
			MarkSkin.Triangles.assign(Raw.Triangles.GetData(), Raw.Triangles.GetData() + Raw.Triangles.Num());
		}
		std::vector<AirLooks::Vec3> Mark;
		Mark.reserve(static_cast<size_t>(Fresh.Vertices.Num() - First));
		for (int32 K = First; K < Fresh.Vertices.Num(); ++K)
		{
			Mark.push_back({ Fresh.Vertices[K].X, Fresh.Vertices[K].Y, Fresh.Vertices[K].Z });
		}
		const FVector Out = Facing.GetSafeNormal();
		AirLooks::Drape(Mark, 0, { Middle.X, Middle.Y, Middle.Z }, { Out.X, Out.Y, Out.Z }, Radius, MarkSkin.Points, MarkSkin.Triangles, &MarkSkin.Facings);
		for (int32 K = First; K < Fresh.Vertices.Num(); ++K)
		{
			const AirLooks::Vec3& P = Mark[static_cast<size_t>(K - First)];
			Fresh.Vertices[K] = FVector(P.X, P.Y, P.Z);
		}
	}
}

FLinearColor FMiniatureMesh::OwnTint(const FString& Name, const FString& Tag)
{
	FLinearColor Country;
	if (!OwnMachines::On() || !NationKit::ForMany(TCHAR_TO_UTF8(*Name)) || !UnitTable::Paint(Tag, Country))
	{
		return FLinearColor::White;
	}
	for (const TCHAR* Form : { TEXT("|near"), TEXT("|far") })
	{
		const TSharedPtr<FRaw>* Held = Read.Find(Name + Form);
		if (Held && Held->IsValid() && (*Held)->PaintColours.Num() > 0)
		{
			const FLinearColor& Coat = (*Held)->PaintColours[0];
			const std::array<double, 3> By = NationKit::Tint({ Coat.R, Coat.G, Coat.B }, { Country.R, Country.G, Country.B });
			return FLinearColor(static_cast<float>(By[0]), static_cast<float>(By[1]), static_cast<float>(By[2]));
		}
	}
	return FLinearColor::White;
}

bool FMiniatureMesh::ShipParts(const FString& Name, TArray<uint8>& OutOf, TArray<FString>& OutNames, TArray<FVector>& OutPivots)
{
	const TSharedPtr<FRaw>* Held = Read.Find(Name + TEXT("|far"));
	if (!Held || !Held->IsValid() || (*Held)->ShipPart.Num() != (*Held)->Points.Num() || (*Held)->ShipPart.Num() == 0)
	{
		return false;
	}
	OutOf = (*Held)->ShipPart;
	OutNames = (*Held)->ShipPartNames;
	OutPivots = (*Held)->ShipPartPivots;
	return true;
}

bool FMiniatureMesh::Sculpted(const FString& Name, const FString& Tag, const FVector& Where, double Metre, double Turn, bool bFar, const TArray<FLinearColor>* Kit)
{
	// (A vehicle's paints are its nation's scheme and the same steel, rubber and canvas for everyone. A figure comes
	// with a kit: the colours of what its nation's soldier wears, by the numbers the figure's maker painted it with.
	// A figure carries no markings and none of a vehicle's wear.)
	const bool bFigure = Kit != nullptr && Kit->Num() > 0;
	static TMap<FString, FMiniatureMesh> Painted;
	const FString Which = Name + (bFar ? TEXT("|far") : TEXT("|near")) + (bTorpedoLoad ? TEXT("|torpedo") : TEXT(""));
	if (!Read.Contains(Which))
	{
		THEATER_SPEED_SCOPE(SculptedRead); // (a model that arrives cold in a frame is named in the long-frame jobs list)
		if (WarmRunning.IsValid() && WarmRunning->Name == Name)
		{
			AdoptWarm(); // (the worker is on this very file: wait for it, never parse it twice)
		}
		if (!Read.Contains(Which))
		{
			AdoptTogether(Name, bTorpedoLoad); // (and so where ReadTogether is or was on it)
		}
		if (!Read.Contains(Which))
		{
			// (not read ahead, or a torpedo load: read here and now, one parse for both forms)
			FWarmJob Job;
			Job.Name = Name;
			ReadModelFile(Name, OldVehiclesFlag(), bTorpedoLoad, ModelFlat(), Job, !bFar, bFar); // (only the form asked for, as before the mend)
			if (Job.Near.IsValid() || Job.Far.IsValid())
			{
				// (a model with no file of its own, such as a ship kind, is not a late read)
				UE_LOG(LogTheater, Display, TEXT("Speed: model %s was read late, in the frame that asked, %.0f ms"), *Name, Job.Seconds * 1000.0);
			}
			InstallRaw(Name, bTorpedoLoad, Job, !bFar, bFar);
		}
	}
	const TSharedPtr<FRaw> Raw = Read[Which];
	if (!Raw.IsValid() || Raw->Points.Num() == 0)
	{
		return false;
	}
	// (kept by its country and by which of the country's dated marks stands: see UnitTable::MarkEra)
	const int32 Era = UnitTable::MarkEra(Tag);
	// (and by whether it is whitewashed for the snow: a vehicle or a gun only, never a figure, an aircraft or a piece of scenery)
	const bool bWash = UnitTable::Wash() && !bFigure && !Raw->bAircraft && !Raw->bPiece && !Raw->bShip;
	// (and, an aircraft with paint by date, by which of its schemes stands in the painter's month: 0 its own colours.
	// With one look for the whole war no scheme stands by the month: Brian, 26 November 2026, paint never by the year)
	const int32 Livery = Raw->bAircraft && !UnitTable::OneLook() ? SchemeStanding(Raw->SchemeFrom) : 0;
	// (the row flyPlaneGrit: on for this build, an aircraft, its paints' roles read; and the strengths asked)
	const bool bGritNow = bPlaneGrit && Raw->bAircraft && Raw->GritRoles.Num() > 0;
	AirGrit::Law GritLaw;
	GritLaw.Soot = PlaneGritBy[0];
	GritLaw.Film = PlaneGritBy[1];
	GritLaw.Lines = PlaneGritBy[2];
	GritLaw.Tone = PlaneGritBy[3];
	GritLaw.Marks = PlaneGritBy[4];
	GritLaw.Own = PlaneGritOwn; // (her own share of it: the key below is the law's, so each share is kept apart)
	// (the row ownmachines, Campaign/OwnMachines.h: a nation that flies another's type flies it in its own roundels)
	const bool bOwnMarks = Raw->bAircraft && OwnMachines::On();
	// (and by whether it is painted with one look for the whole war: see UnitTable::OneLook)
	const FString Key = (Era > 0 ? FString::Printf(TEXT("%s|%s|%d"), *Which, *Tag, Era) : Which + TEXT("|") + Tag) + (bWash ? TEXT("|wash") : TEXT(""))
		+ (UnitTable::CloseMarks() ? TEXT("|close") : TEXT("")) + (Livery > 0 ? FString::Printf(TEXT("|scheme%d"), Livery) : FString())
		+ (UnitTable::OneLook() ? TEXT("|one") : TEXT(""))
		// (and by whether an aircraft of another country's make wears its owner's marks: the row ownmachines)
		+ (bOwnMarks ? TEXT("|own") : TEXT(""))
		+ (bGroupTriangle && Raw->bAircraft ? TEXT("|triangle") : TEXT("")) + (bMarkFit && Raw->bAircraft ? TEXT("|fit") : TEXT("")) + (SwedenUnderOnly(Tag, Raw->bAircraft) ? TEXT("|underonly") : TEXT(""))
		// (and by whether it is dirtied as a machine that has flown: an aircraft built for the air battle with the row
		// flyPlaneGrit on, by the strengths asked; FMiniatureMesh::bPlaneGrit)
		+ (bGritNow ? FString::Printf(TEXT("|grit%d"), AirGrit::KeyOf(GritLaw)) : FString())
		// (and by whether it is shaded in its corners: an aircraft whose file carries a shade, built for the air battle
		// with the row flyPlaneShade on; FMiniatureMesh::bPlaneShade)
		+ (bPlaneShade && Raw->bAircraft && Raw->Worn.Num() > 0 ? FString::Printf(TEXT("|shade%d"), FMath::RoundToInt(PlaneShadeBy * 100.0f)) : FString())
		+ (Raw->bShip ? FString(UTF8_TO_TCHAR(ShipPaintCore::KeyOf(ShipPaint).c_str())) : FString()) // (nothing for today's paint: Battle/ShipPaintCore)
		// (and by the navy's own greys, where a ship of the campaign map wears them over another's or the plain ones: bShipCoat)
		+ (bShipCoat && Raw->bShip ? FString::Printf(TEXT("|coat%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%s,%s"), ShipHullBy.R, ShipHullBy.G, ShipHullBy.B, ShipUpperBy.R, ShipUpperBy.G, ShipUpperBy.B,
			*ShipPlanksAs.ToFColor(true).ToHex(), *ShipDeckAs.ToFColor(true).ToHex()) : FString());
	FMiniatureMesh* Model = Painted.Find(Key);
	if (!Model)
	{
		// Painted for the nation: its vehicles' own colour and a darker shade of it, and the same steel, rubber,
		// wood and canvas for everyone. Painted metal is marked as such, so that the pieces' material chips it.
		const FLinearColor Paint = VehicleColour(Tag);
		const FLinearColor Colours[9] = {
			Paint, Paint * 0.7f, FLinearColor(FColor::FromHex(TEXT("3B3733"))), FLinearColor(FColor::FromHex(TEXT("1F1F21"))), FLinearColor(FColor::FromHex(TEXT("7A5C3A"))),
			FLinearColor(FColor::FromHex(TEXT("6C6E72"))), FLinearColor(FColor::FromHex(TEXT("857F5C"))), FLinearColor(FColor::FromHex(TEXT("27313A"))), FLinearColor(FColor::FromHex(TEXT("6B4A32"))) };
		static const bool bMetal[9] = { true, true, true, false, false, true, false, false, true };
		FMiniatureMesh Fresh;
		// (the dust of the road on the tracks and the lower hull, as on the code-built vehicles; a little on a figure's boots)
		Fresh.DustFoot = 0.0;
		Fresh.DustTop = bFigure ? 0.5 : 1.0;
		Fresh.DustAmount = bFigure ? 0.4f : 0.85f;
		if (!bFigure)
		{
			Fresh.Dust = FColor(124, 102, 74);
		}
		if (Raw->bPiece || Raw->bShip)
		{
			Fresh.DustAmount = 0.0f; // (no dust of the road on a ship)
		}
		// (tc.Map.TrueShips: the greys of the navy that sails her laid over her file's own, for as long as she is painted)
		TArray<FLinearColor> HullPaints = Raw->PaintColours;
		for (int32 Coat = 0; bShipCoat && Raw->bShip && Coat < HullPaints.Num(); ++Coat)
		{
			const uint8 Part = Raw->ShipCoats.IsValidIndex(Coat) ? Raw->ShipCoats[Coat] : 0;
			HullPaints[Coat] = Part == 1 ? HullPaints[Coat] * ShipHullBy : Part == 2 ? HullPaints[Coat] * ShipUpperBy : Part == 3 ? ShipPlanksAs : Part == 4 ? ShipDeckAs : HullPaints[Coat];
		}
		TGuardValue<TArray<FLinearColor>> Greys(Raw->PaintColours, HullPaints);
		// An aircraft's paints are its own: the file gives the colour of each. (A plain machine built for any nation takes
		// that nation's colour for its upper surfaces, a darker one for the patches, and darker again for its nose.)
		TArray<FLinearColor> PlanePaints = Raw->PaintColours;
		if (Raw->bAircraft)
		{
			Fresh.DustAmount = 0.0f; // (no dust of the road on a machine in the air)
			// (its paint by date, where one of its schemes stands: laid over its own colours, paint by paint)
			if (Livery > 0 && Raw->Schemes.IsValidIndex(Livery - 1))
			{
				for (const TPair<int32, FLinearColor>& Each : Raw->Schemes[Livery - 1].Colours)
				{
					if (PlanePaints.IsValidIndex(Each.Key))
					{
						PlanePaints[Each.Key] = Each.Value;
					}
				}
			}
			if (bOwnMarks && Raw->bNationPaint && NationKit::ForMany(TCHAR_TO_UTF8(*Name)))
			{
				// (one of the countries' own aircraft, the row ownmachines: her painted coat turned toward the country's paint, as
				// her sheets are in the battle, so that she is one colour near and far. The upper surfaces, the underside, the nose
				// and the spinner; never her metal, her glass or her cockpit)
				const FLinearColor Turned = OwnTint(Name, Tag);
				for (const int32 Coated : { 0, 1, 2, 3, 4, 15 })
				{
					if (PlanePaints.IsValidIndex(Coated))
					{
						PlanePaints[Coated] = PlanePaints[Coated] * Turned;
					}
				}
			}
			else if (Raw->bNationPaint && PlanePaints.Num() > 15)
			{
				// (Brian, 18 November 2026: "make the camoflage reflect their terrian". The table's paint is now the colour of
				// the country's home ground, and where it gives a second colour that one fills the patches.)
				FLinearColor Second;
				PlanePaints[0] = Paint;
				PlanePaints[1] = UnitTable::Paint2(Tag, Second) ? Second : Paint * 0.72f;
				PlanePaints[3] = Paint * 0.6f;
				PlanePaints[4] = Paint * 0.6f;
				PlanePaints[15] = FMath::Lerp(Paint, PlanePaints[11], 0.5f);
			}
		}
		// (Brian, 26 November 2026: "have the paint be on it regardless of the year". One look for the whole war: a
		// machine that comes into service later wears the coat of the one it follows, where the art director's table
		// gives it one, laid over its own file's colours by their numbers; and its side number is in that coat's ink.
		// The Fw 190 in the Bf 109's greens; the Mustang in her own bare metal with black bands. See UnitTable::OneLook.)
		FLinearColor SideInk = Raw->NumberInk;
		if (Raw->bAircraft)
		{
			TMap<int32, FLinearColor> CoatLaid;
			FLinearColor InkLaid = SideInk;
			bool bInkLaid = false;
			if (UnitTable::OneLookCoat(Name, CoatLaid, InkLaid, bInkLaid))
			{
				for (const TPair<int32, FLinearColor>& OneOver : CoatLaid)
				{
					if (PlanePaints.IsValidIndex(OneOver.Key))
					{
						PlanePaints[OneOver.Key] = OneOver.Value;
					}
				}
				if (bInkLaid)
				{
					SideInk = InkLaid;
				}
			}
		}
		// (the whitewash of winter, where it is asked for: its streaks are a few to the vehicle's length)
		const FLinearColor WashWhite(FColor(224, 224, 214));
		const double WashGrain = 26.0 / FMath::Max(FBox(Raw->Points).GetSize().GetMax(), 0.01);
		// (Brian, 18 November 2026: "make the camoflage reflect their terrian"; the art director's winter wash: "on snow,
		// lay a worn, streaky white wash at about 70% over the base coat". Brushed on by the crew: it runs in streaks
		// down the plates, lies thinner in patches where it has worn, and thinner still on what faces the ground,
		// where no brush went. The marks are painted round, and stay.)
		// (The art director on seeing the first of it, 02:27Z on 19 November: it read as "a fresh, even cream paint job".
		// She asked for white in strokes and patches with the base coat showing through in streaks, most of all round
		// hatches, edges, the gun and where the crew climb; the lower hull and running gear in grey-brown grime and
		// slush, not white; about six or seven parts in ten covered, but unevenly. So: long strokes, down the sides
		// and along the top, and broad patches, cut off sharply enough that coat shows between them; none where the
		// model says the paint is worn; none low down, where the coat is mired instead.)
		const double WashHigh = FMath::Max(FBox(Raw->Points).Max.Z, 0.01);
		const FLinearColor Slush(FColor(98, 90, 78));
		auto Mired = [&Raw, &Slush, WashHigh](const FLinearColor& Coat, int32 K, float Most)
		{
			const float Up = static_cast<float>(Raw->Points[K].Z / WashHigh);
			return FMath::Lerp(Coat, Slush, Most * (1.0f - FMath::SmoothStep(0.16f, 0.36f, Up)));
		};
		auto Washed = [&Raw, &WashWhite, &Mired, WashGrain, WashHigh](const FLinearColor& Coat, int32 K)
		{
			const FVector& At = Raw->Points[K];
			const FVector& Out = Raw->Facings[K];
			const float Up = static_cast<float>(At.Z / WashHigh);
			const FVector Brush = Out.Z > 0.6
				? FVector(At.Y * WashGrain * 1.9, At.X * WashGrain * 0.35, 3.1)
				: FVector((At.X + At.Y * 0.6) * WashGrain * 1.9, At.Z * WashGrain * 0.35, 7.7);
			const float Stroke = FMath::PerlinNoise3D(Brush);
			const float Patch = FMath::PerlinNoise3D(At * (WashGrain * 0.28) + FVector(11.3, 4.1, 8.6));
			const float Worn = Raw->Wear.IsValidIndex(K) ? FMath::Clamp(Raw->Wear[K], 0, 100) / 100.0f : 0.0f;
			float Laid = FMath::SmoothStep(-0.04f, 0.18f, 0.6f * Stroke + 0.75f * Patch + 0.18f);
			Laid *= 1.0f - 0.85f * Worn;
			Laid *= FMath::SmoothStep(0.24f, 0.42f, Up);
			Laid *= FMath::Lerp(0.35f, 1.0f, FMath::Clamp(0.85f + static_cast<float>(Out.Z), 0.0f, 1.0f));
			return FMath::Lerp(Mired(Coat, K, 0.62f), WashWhite, 0.9f * Laid);
		};
		// (A battle vehicle's coat: the nation's paint, its second colour in the blotches where the table gives it one,
		// and a shade of the paint for what lies in shadow under the hull.)
		FLinearColor BattleSecond = Paint;
		UnitTable::Paint2(Tag, BattleSecond);
		// (a ship file's colours that are not a point's own paint, for Battle/ShipPaintCore: its rust, the reader's dried salt
		// and, where it has more than eight paints, its black for soot; each as the engine's linear colour, as made here)
		ShipPaintCore::Palette ShipColours;
		if (Raw->bShip)
		{
			ShipColours.Rust = { Raw->Rust.R, Raw->Rust.G, Raw->Rust.B, Raw->Rust.A };
			const FLinearColor DriedSalt(FColor(214, 210, 198));
			ShipColours.Salt = { DriedSalt.R, DriedSalt.G, DriedSalt.B, DriedSalt.A };
			ShipColours.bSoot = Raw->PaintColours.Num() > 8;
			if (ShipColours.bSoot)
			{
				ShipColours.Soot = { Raw->PaintColours[8].R, Raw->PaintColours[8].G, Raw->PaintColours[8].B, Raw->PaintColours[8].A };
			}
		}
		// (under the sea battle's skin only: which of her stained points lie at the foot of a run with its body above them,
		// in her own up axis, the file's z; only those take the rust's film, and of them none her salt lies on or beside.
		// Battle/ShipPaintCore's BodyAbove, from the same wear, salt and paints the ship branch hands the core, the file's own
		// triangles, and each point's facing, so the underside of a plate never takes the film of its top; and which of her
		// painted points lie on a foot's salt line, at the foot of a deckhouse or mount, where her salt beats a run's body)
		std::vector<uint8_t> ShipRuns;
		if (Raw->bShip && ShipPaint.bRustRamp && Raw->PaintColours.Num() > 0)
		{
			std::vector<ShipPaintCore::RunPoint> Runs(static_cast<size_t>(Raw->Points.Num()));
			for (int32 K = 0; K < Raw->Points.Num(); ++K)
			{
				const int32 Kind = FMath::Clamp(Raw->Paints[K], 0, Raw->PaintColours.Num() - 1);
				ShipPaintCore::RunPoint& Run = Runs[static_cast<size_t>(K)];
				Run.X = Raw->Points[K].X;
				Run.Y = Raw->Points[K].Y;
				Run.Z = Raw->Points[K].Z;
				Run.FX = Raw->Facings[K].X;
				Run.FY = Raw->Facings[K].Y;
				Run.FZ = Raw->Facings[K].Z;
				Run.Wear = Raw->Wear.IsValidIndex(K) ? FMath::Clamp(Raw->Wear[K], 0, 100) : 0;
				Run.Salt = Raw->Salt.IsValidIndex(K) ? Raw->Salt[K] : -1;
				Run.bPainted = Raw->ShipPainted.IsValidIndex(Kind) && Raw->ShipPainted[Kind];
			}
			ShipRuns = ShipPaintCore::BodyAbove(Runs, Raw->Triangles.GetData(), static_cast<size_t>(Raw->Triangles.Num()));
		}
		// (painted metal chips: upper and under surfaces, nose, spinner, guns, legs, a bomb. Glass, rubber, scribed lines and soot do not.)
		static const bool bPlaneMetal[18] = { true, true, true, true, true, false, false, true, false, false, false, false, false, true, true, false, false, false };
		// (The row flyPlaneGrit: the dirt of every point of an aircraft, worked out once from her file's own lists, in the
		// file's own axes (her nose toward +X there and her right hand at +Y: the model holds both turned about). With
		// the row off the list is empty and nothing below is changed.)
		std::vector<AirGrit::Mark> GritMarks;
		std::vector<double> GritPoints, GritFacings;
		std::vector<AirGrit::Role> GritRolesNow;
		AirGrit::Shape GritShape;
		float GritSooty[3] = { AirGrit::SootRgb[0], AirGrit::SootRgb[1], AirGrit::SootRgb[2] };
		if (bGritNow && Raw->Paints.Num() == Raw->Points.Num())
		{
			const int32 GritCount = Raw->Points.Num();
			GritPoints.reserve(static_cast<size_t>(GritCount) * 3);
			GritFacings.reserve(static_cast<size_t>(GritCount) * 3);
			for (int32 GritK = 0; GritK < GritCount; ++GritK)
			{
				const FVector& GritPoint = Raw->Points[GritK];
				const FVector GritFacing = Raw->Facings.IsValidIndex(GritK) ? Raw->Facings[GritK] : FVector::UpVector;
				GritPoints.push_back(-GritPoint.X);
				GritPoints.push_back(-GritPoint.Y);
				GritPoints.push_back(GritPoint.Z);
				GritFacings.push_back(-GritFacing.X);
				GritFacings.push_back(-GritFacing.Y);
				GritFacings.push_back(GritFacing.Z);
			}
			for (const uint8 GritRole : Raw->GritRoles)
			{
				GritRolesNow.push_back(static_cast<AirGrit::Role>(GritRole));
			}
			GritShape.Points = GritPoints.data();
			GritShape.Facings = GritFacings.data();
			GritShape.Paints = Raw->Paints.GetData();
			GritShape.Soot = Raw->Soot.Num() == GritCount ? Raw->Soot.GetData() : nullptr;
			GritShape.Wear = Raw->Wear.Num() == GritCount ? Raw->Wear.GetData() : nullptr;
			GritShape.Shade = Raw->Worn.Num() == GritCount ? Raw->Worn.GetData() : nullptr;
			GritShape.Count = static_cast<size_t>(GritCount);
			GritMarks = AirGrit::Lay(GritShape, GritRolesNow, GritLaw);
			if (PlanePaints.Num() > 11)
			{
				GritSooty[0] = PlanePaints[11].R;
				GritSooty[1] = PlanePaints[11].G;
				GritSooty[2] = PlanePaints[11].B;
			}
		}
		for (int32 K = 0; K < Raw->Points.Num(); ++K)
		{
			if (Raw->bShip && Raw->PaintColours.Num() > 0)
			{
				// (The ship modeller's paints, by the file's own names (hull, upper, deck, planks, steel, black, canvas, glass, ...),
				// each in the file's own colour. Painted steel is metal and chips where the file says it is worn, in her rust's
				// own streaks; soot from her funnels and guns darkens what it lies on; dried salt whitens her sides low down.
				// Wood, canvas, rope, cork, lino, glass, a tarpaulin, a crate: not metal. The sum is Battle/ShipPaintCore's, today's
				// bit for bit unless the sea battle's stage asks otherwise: Tools/ship_detail/ship_paint_test.cpp.)
				const int32 Kind = FMath::Clamp(Raw->Paints[K], 0, Raw->PaintColours.Num() - 1);
				const bool bShipSteel = Raw->ShipMetal.IsValidIndex(Kind) && Raw->ShipMetal[Kind];
				const int32 Worn = Raw->Wear.IsValidIndex(K) ? FMath::Clamp(Raw->Wear[K], 0, 100) : 0;
				const FLinearColor& Own = Raw->PaintColours[Kind];
				ShipPaintCore::Point At;
				At.Paint = { Own.R, Own.G, Own.B, Own.A };
				At.bPainted = Raw->ShipPainted.IsValidIndex(Kind) && Raw->ShipPainted[Kind];
				At.Wear = Worn;
				At.Salt = Raw->Salt.IsValidIndex(K) ? Raw->Salt[K] : -1;
				At.Soot = Raw->Soot.IsValidIndex(K) ? Raw->Soot[K] : -1;
				At.Shade = Raw->Worn.IsValidIndex(K) ? Raw->Worn[K] : -1.0f;
				At.X = Raw->Points[K].X;
				At.Y = Raw->Points[K].Y;
				At.Z = Raw->Points[K].Z;
				At.bDeckWood = Raw->ShipPlanks.IsValidIndex(Kind) && Raw->ShipPlanks[Kind];
				const uint8_t RunMark = static_cast<size_t>(K) < ShipRuns.size() ? ShipRuns[static_cast<size_t>(K)] : 0;
				At.bBodyAbove = (RunMark & ShipPaintCore::FootMark) != 0;
				At.bBesideSalt = (RunMark & ShipPaintCore::SaltMark) != 0;
				At.bFootLine = (RunMark & ShipPaintCore::FootLineMark) != 0;
				const ShipPaintCore::Linear Coat = ShipPaintCore::Paint(At, ShipColours, ShipPaint);
				// (the finish, the material's metal on steel: 128 less half the wear, as ever; under the skin a point it paints as
				// unworn keeps the unworn 128, so its whole vertex is the unworn point's: Battle/ShipPaintCore's SteelFinish)
				Fresh.Finish = bShipSteel ? ShipPaintCore::SteelFinish(At, ShipPaint) : 255;
				Fresh.Add(Raw->Points[K], Raw->Facings[K], FLinearColor(Coat.R, Coat.G, Coat.B, Coat.A).ToFColor(true));
				continue;
			}
			if (Raw->bAircraft && PlanePaints.Num() > 0)
			{
				const int32 Kind = FMath::Clamp(Raw->Paints[K], 0, PlanePaints.Num() - 1);
				const int32 Worn = Raw->Wear.IsValidIndex(K) ? FMath::Clamp(Raw->Wear[K], 0, 100) : 0;
				Fresh.Finish = Kind < 18 && bPlaneMetal[Kind] ? static_cast<uint8>(128 - Worn) : 255;
				// (The art director's round 21: a camouflage's edge was a staircase and an exhaust's stain a hard spike. A
				// point of the upper surfaces says how far it is into the second colour, and any point how sooted it is:
				// mixed here point by point, the patches have a smooth soft edge and the stain feathers away.)
				FLinearColor Shade = PlanePaints[Kind];
				if (Kind == 0 && PlanePaints.Num() > 1 && Raw->Blend.IsValidIndex(K) && Raw->Blend[K] > 0)
				{
					Shade = FMath::Lerp(PlanePaints[0], PlanePaints[1], FMath::Min(Raw->Blend[K], 100) / 100.0f);
				}
				if (PlanePaints.Num() > 11 && Raw->Soot.IsValidIndex(K) && Raw->Soot[K] > 0)
				{
					Shade = FMath::Lerp(Shade, PlanePaints[11], 0.72f * FMath::Min(Raw->Soot[K], 100) / 100.0f);
				}
				// (The row flyPlaneGrit, 23 December 2026: what a season's flying has left on the point, worked out from the
				// file's own lists before this loop (Battle/AirGrit.h): toward the soot, toward the grime, then the light
				// its panel keeps. Off, or a clean mark: nothing is done here.)
				if (GritMarks.size() > static_cast<size_t>(K) && !GritMarks[static_cast<size_t>(K)].Clean())
				{
					float GritInk[3] = { Shade.R, Shade.G, Shade.B };
					AirGrit::Paint(GritMarks[static_cast<size_t>(K)], GritSooty, GritInk);
					Shade = FLinearColor(GritInk[0], GritInk[1], GritInk[2], Shade.A);
				}
				// (The row flyPlaneShade, 15 December 2026: the file's own shade at the point, the shadow in its corners
				// and its grime as Blender baked them (Tools/plane_shade.py), darkens its finished colour. Off, or a
				// file with none: nothing is done here.)
				if (bPlaneShade && Raw->Worn.IsValidIndex(K) && Raw->Worn[K] < 1.0f)
				{
					const float PlaneKept = 1.0f - FMath::Clamp(PlaneShadeBy, 0.0f, 1.5f) * (1.0f - Raw->Worn[K]);
					const float PlaneLit = FMath::Clamp(PlaneKept, 0.2f, 1.0f);
					Shade = FLinearColor(Shade.R * PlaneLit, Shade.G * PlaneLit, Shade.B * PlaneLit, Shade.A);
				}
				Fresh.Add(Raw->Points[K], Raw->Facings[K], Shade.ToFColor(true));
				continue;
			}
			if (Raw->bPiece && Raw->PaintColours.Num() > 0)
			{
				Fresh.Finish = 255;
				Fresh.Add(Raw->Points[K], Raw->Facings[K], Raw->PaintColours[FMath::Clamp(Raw->Paints[K], 0, Raw->PaintColours.Num() - 1)].ToFColor(true));
				continue;
			}
			if (bFigure)
			{
				Fresh.Finish = 255;
				// (its kit's colour for the point's paint, darkened by the point's own wear where the figure carries any)
				FLinearColor Dress = (*Kit)[FMath::Clamp(Raw->Paints[K], 0, Kit->Num() - 1)];
				if (Raw->Worn.IsValidIndex(K) && Raw->Worn[K] < 1.0f)
				{
					Dress = FLinearColor(Dress.R * Raw->Worn[K], Dress.G * Raw->Worn[K], Dress.B * Raw->Worn[K], Dress.A);
				}
				Fresh.Add(Raw->Points[K], Raw->Facings[K], Dress.ToFColor(true));
				continue;
			}
			if (Raw->bBattle && Raw->PaintColours.Num() > 11)
			{
				// (The vehicle modeller's paints: 0 upper, 1 upper2, 2 shade, 3 track, 4 rubber, 5 steel, 6 bright, 7 wood,
				// 8 canvas, 9 glass, 10 black, 11 rust and on, each in the file's own colour but the coat's three. The
				// coat chips where the file says it is worn; tracks, steel and rust are bare metal.)
				const int32 Kind = FMath::Clamp(Raw->Paints[K], 0, Raw->PaintColours.Num() - 1);
				const int32 Worn = Raw->Wear.IsValidIndex(K) ? FMath::Clamp(Raw->Wear[K], 0, 100) : 0;
				Fresh.Finish = Kind <= 2 ? static_cast<uint8>(128 - Worn) : (Kind == 3 || Kind == 5 || Kind == 6 || Kind == 11) ? 128 : 255;
				FLinearColor Coat = Raw->PaintColours[Kind];
				if (Kind <= 1)
				{
					// (the art director's sheet: an American vehicle's olive is faded by the sun on what faces the sky)
					const FLinearColor First = Tag == TEXT("USA") && Raw->Facings[K].Z > 0.7 ? FLinearColor(FColor(106, 112, 72)) : Paint;
					const float Into = Kind == 1 ? 1.0f : Raw->Blend.IsValidIndex(K) ? FMath::Clamp(Raw->Blend[K], 0, 100) / 100.0f : 0.0f;
					Coat = FMath::Lerp(First, BattleSecond, Into);
				}
				else if (Kind == 2)
				{
					Coat = Paint * 0.64f;
				}
				if (bWash && Kind <= 2)
				{
					Coat = Washed(Coat, K);
				}
				else if (bWash && Kind <= 5)
				{
					Coat = Mired(Coat, K, 0.5f); // (tracks, tyres and steel low down: grey-brown with slush)
				}
				if (Raw->Soot.IsValidIndex(K) && Raw->Soot[K] > 4)
				{
					Coat = FMath::Lerp(Coat, Raw->PaintColours[10], 0.72f * FMath::Min(Raw->Soot[K], 100) / 100.0f);
				}
				Fresh.Add(Raw->Points[K], Raw->Facings[K], Coat.ToFColor(true));
				continue;
			}
			if (Raw->Paints[K] == 9)
			{
				// (the thin line that parts two fields of a camouflage: paint on the plate, in the file's own colour)
				Fresh.Finish = 128;
				Fresh.Add(Raw->Points[K], Raw->Facings[K], Raw->FieldStripe.ToFColor(true));
				continue;
			}
			const int32 Kind = FMath::Clamp(Raw->Paints[K], 0, 8);
			Fresh.Finish = bMetal[Kind] ? 128 : 255;
			// (The art director's sheet: an American vehicle's olive is faded by the sun on what faces the sky, to (106, 112, 72).)
			const bool bFadedTop = Kind == 0 && Tag == TEXT("USA") && Raw->Facings[K].Z > 0.7;
			FLinearColor Coat = bFadedTop ? FLinearColor(FColor(106, 112, 72)) : Colours[Kind];
			if (Raw->bFields && Kind == 0 && Raw->FieldA.IsValidIndex(K) && Raw->FieldB.IsValidIndex(K))
			{
				// (a camouflage in fields: the plate's own colour, with the second and third mixed in as far as the point lies in each)
				Coat = FMath::Lerp(Coat, Raw->FieldColourA, FMath::Clamp(Raw->FieldA[K], 0, 100) / 100.0f);
				Coat = FMath::Lerp(Coat, Raw->FieldColourB, FMath::Clamp(Raw->FieldB[K], 0, 100) / 100.0f);
			}
			if (bWash && Kind <= 1)
			{
				Coat = Washed(Coat, K);
			}
			else if (bWash && Kind <= 3)
			{
				Coat = Mired(Coat, K, 0.5f); // (tracks and tyres low down: grey-brown with slush)
			}
			Fresh.Add(Raw->Points[K], Raw->Facings[K], Coat.ToFColor(true));
		}
		for (int32 K = 0; K + 2 < Raw->Triangles.Num(); K += 3)
		{
			const int32 A = Raw->Triangles[K], B = Raw->Triangles[K + 1], C = Raw->Triangles[K + 2];
			if (Raw->Points.IsValidIndex(A) && Raw->Points.IsValidIndex(B) && Raw->Points.IsValidIndex(C))
			{
				Fresh.Face(A, B, C, Raw->Facings[A] + Raw->Facings[B] + Raw->Facings[C]);
			}
		}
		// An aircraft's markings, where its maker put them: the nation's own on its sides, its wings and its fin, and a
		// number on each side that reads the right way from either.
		if (Raw->bAircraft)
		{
			FMarkSkin MarkSkin; // (the row flyMarkFit: the model's faces, brought in once for all its marks when the first is laid)
			const int32 Number = 1 + static_cast<int32>(GetTypeHash(Tag + Name) % 14);
			// (its number in its scheme's ink where the standing scheme gives one: white on olive drab, black on bare metal)
			if (Livery > 0 && Raw->Schemes.IsValidIndex(Livery - 1) && Raw->Schemes[Livery - 1].bInk)
			{
				SideInk = Raw->Schemes[Livery - 1].Ink;
			}
			for (const FRaw::FMark& Mark : Raw->PlaneMarks)
			{
				// (A dominion flying a British machine wears the British marks the model names, until its own wartime
				// roundel stands: then the roundels on its sides and wings are its own. The fin flash stays.)
				const bool bOwnNow = Era > 0 && (Mark.Tag == TEXT("UK") || Mark.Tag == TEXT("UK-A1") || Mark.Tag == TEXT("UK-B"));
				// (With the row ownmachines a Greek Spitfire wears Greece's roundels, and Greece's stripes or none on its rudder:
				// NationKit::Borrowed says whose marks give way.)
				const std::string MakersMark = TCHAR_TO_UTF8(*Mark.Tag);
				const bool bBorrowed = bOwnMarks && NationKit::Borrowed(MakersMark, TCHAR_TO_UTF8(*Tag));
				if (bBorrowed && NationKit::OfAUnit(MakersMark))
				{
					continue;
				}
				FString What = Mark.Tag == TEXT("*") || bOwnNow || bBorrowed ? Tag : Mark.Tag;
				// (The rudder. "*FIN" on a plain machine is its owner's stripes, where the table gives the country any; a
				// country with none has a bare rudder. A dominion's British machine keeps the British flash until its own
				// dated roundel stands, and then wears its own stripes: the art director, 19 November 2026, "the fin flash
				// follows the roundel".)
				bool bFinUpright = true;
				TArray<FLinearColor> FinBands;
				const bool bHasFin = UnitTable::Fin(Tag, bFinUpright, FinBands);
				if (Mark.Tag == TEXT("*FIN") || (bBorrowed && NationKit::OnRudder(MakersMark)))
				{
					if (!bHasFin)
					{
						continue;
					}
					What = TEXT("FIN:") + Tag;
				}
				else if (Mark.Tag == TEXT("UK-FIN") && Era > 0 && bHasFin)
				{
					What = TEXT("FIN:") + Tag;
				}
				// (Sweden's three crowns, the order Go 248/1940: under the wings and on the fuselage only, until the upper wings
				// had them again (order A65/1944, December 1944, after three S 16s were lost in May and June): hhogman.se's
				// Swedish markings page. Her own mark on an upper wing is left off before then.)
				if (What == Tag && Mark.Facing.Z > 0.7 && SwedenUnderOnly(Tag, Raw->bAircraft))
				{
					continue;
				}
				for (const double Hand : { 1.0, -1.0 })
				{
					if (Hand < 0.0 && !Mark.bBoth)
					{
						continue;
					}
					TGuardValue<uint8> Metal(Fresh.Finish, 128);
					const FVector At(Mark.At.X, Hand * Mark.At.Y, Mark.At.Z), Facing(Mark.Facing.X, Hand * Mark.Facing.Y, Mark.Facing.Z);
					// (The maker's own rudder stripes, "FRA-FIN": blue, white and red, blue toward the nose; and Savoy's
					// white cross with a small plain shield at its middle, "ITA-CROSS". Neither is a mark WingMarking
					// knows: both wore its plain white disc with a grey middle, standing off the tail (the art director,
					// 24 November). They fill the rudder's place as the table's stripes do.)
					const bool bOwnBands = !What.StartsWith(TEXT("FIN:")) && Mark.Bands.Num() > 0;
					const bool bSavoy = Mark.Tag == TEXT("ITA-CROSS") && !bBorrowed;
					if ((What.StartsWith(TEXT("FIN:")) || bOwnBands || bSavoy) && Mark.Quad.Num() == 4)
					{
						// (the stripes fill the rudder's own four-cornered place, a hair off the skin on the face the mark
						// faces: each side of a single fin, or the one face of one of twin fins the maker named)
						const double Out = Hand * Mark.Facing.Y >= 0.0 ? 1.0 : -1.0;
						const FVector Outward(0.0, Out, 0.0);
						auto Corner = [&Mark, Hand, Out](const FVector2D& P, double Hair = 0.006) { return FVector(P.X, Hand * Mark.At.Y + Out * Hair, P.Y); };
						const FVector2D LowLead = Mark.Quad[0], LowTrail = Mark.Quad[1], HighTrail = Mark.Quad[2], HighLead = Mark.Quad[3];
						if (bSavoy)
						{
							// (the cross's arms the rudder's whole height and its whole chord, about a quarter of the chord wide;
							// the shield a third of the chord across, blue edged, red, with its own white cross)
							auto Place = [&](double U, double V) { return FMath::Lerp(FMath::Lerp(LowLead, LowTrail, U), FMath::Lerp(HighLead, HighTrail, U), V); };
							const double Chord = FMath::Max(0.05, FVector2D::Distance(Place(0.0, 0.5), Place(1.0, 0.5)));
							const double Tall = FMath::Max(0.05, FVector2D::Distance(Place(0.5, 0.0), Place(0.5, 1.0)));
							auto Patch = [&](double U0, double V0, double U1, double V1, const FColor& Ink, double Hair)
							{
								Fresh.Quad(Corner(Place(U0, V0), Hair), Corner(Place(U1, V0), Hair), Corner(Place(U1, V1), Hair), Corner(Place(U0, V1), Hair), Outward, Ink);
							};
							const FColor White = FLinearColor(FColor::FromHex(TEXT("F2F0E8"))).ToFColor(true);
							const FColor Red = FLinearColor(FColor::FromHex(TEXT("C8102E"))).ToFColor(true);
							const FColor Blue = FLinearColor(FColor::FromHex(TEXT("1F3A93"))).ToFColor(true);
							const double ArmU = 0.12, ArmV = 0.12 * Chord / Tall;
							Patch(0.5 - ArmU, 0.0, 0.5 + ArmU, 1.0, White, 0.006);
							Patch(0.0, 0.5 - ArmV, 0.5 - ArmU, 0.5 + ArmV, White, 0.006);
							Patch(0.5 + ArmU, 0.5 - ArmV, 1.0, 0.5 + ArmV, White, 0.006);
							// (the shield: a flat top, straight sides and a round foot, as a fan from its middle)
							auto Shield = [&](double Across, const FColor& Ink, double Hair)
							{
								TArray<FVector2D> Edge;
								const double Half = 0.5 * Across, Top = 0.62 * Across, Foot = -0.62 * Across, Bend = Foot + Half;
								Edge.Add(FVector2D(-Half, Top));
								Edge.Add(FVector2D(Half, Top));
								for (int32 K = 0; K <= 8; ++K)
								{
									const double Angle = -UE_DOUBLE_HALF_PI * K / 8.0;
									Edge.Add(FVector2D(Half * FMath::Cos(Angle), Bend + Half * FMath::Sin(Angle)));
								}
								for (int32 K = 7; K >= 0; --K)
								{
									Edge.Add(FVector2D(-Edge[2 + K].X, Edge[2 + K].Y));
								}
								const int32 Middle = Fresh.Add(Corner(Place(0.5, 0.5), Hair), Outward, Ink);
								TArray<int32> Ring;
								for (const FVector2D& E : Edge)
								{
									Ring.Add(Fresh.Add(Corner(Place(0.5 + E.X / Chord, 0.5 + E.Y / Tall), Hair), Outward, Ink));
								}
								for (int32 K = 0; K < Ring.Num(); ++K)
								{
									Fresh.Face(Middle, Ring[K], Ring[(K + 1) % Ring.Num()], Outward);
								}
							};
							Shield(0.34 * Chord, Blue, 0.009);
							Shield(0.27 * Chord, Red, 0.012);
							const double SmallU = 0.035, SmallV = 0.035 * Chord / Tall, ReachU = 0.1, ReachV = 0.13 * Chord / Tall;
							Patch(0.5 - SmallU, 0.5 - ReachV, 0.5 + SmallU, 0.5 + ReachV, White, 0.015);
							Patch(0.5 - ReachU, 0.5 - SmallV, 0.5 - SmallU, 0.5 + SmallV, White, 0.015);
							Patch(0.5 + SmallU, 0.5 - SmallV, 0.5 + ReachU, 0.5 + SmallV, White, 0.015);
							continue;
						}
						const TArray<FLinearColor>& Stripes = bOwnBands ? Mark.Bands : FinBands;
						const bool bUpright = bOwnBands ? Mark.bBandsUpright : bFinUpright;
						const int32 Count = Stripes.Num();
						for (int32 K = 0; K < Count; ++K)
						{
							const double A = static_cast<double>(K) / Count, B = static_cast<double>(K + 1) / Count;
							const FColor Ink = Stripes[K].ToFColor(true);
							if (bUpright)
							{
								Fresh.Quad(Corner(FMath::Lerp(LowLead, LowTrail, A)), Corner(FMath::Lerp(LowLead, LowTrail, B)), Corner(FMath::Lerp(HighLead, HighTrail, B)), Corner(FMath::Lerp(HighLead, HighTrail, A)),
									Outward, Ink);
							}
							else
							{
								Fresh.Quad(Corner(FMath::Lerp(HighLead, LowLead, A)), Corner(FMath::Lerp(HighTrail, LowTrail, A)), Corner(FMath::Lerp(HighTrail, LowTrail, B)), Corner(FMath::Lerp(HighLead, LowLead, B)),
									Outward, Ink);
							}
						}
						continue;
					}
					if (Mark.Tag == TEXT("#"))
					{
						Fresh.PaintedNumerals(At, Mark.Radius, Number, Facing, SideInk);
					}
					else if (Mark.Tag == TEXT("USA-GROUP"))
					{
						// (the white square a bomb group's letter stands on, Brian, 23 December 2026: "where is the bomber
						// group division symbols on the tail"; the letter is each aircraft's own, Battle/AirHullOwn.h. In
						// four by four, so that it follows the skin under it. Or, for a group of the division that wore
						// one, a white triangle, its foot where AirHullOwn has it from the square's own place.)
						const int32 MarkFirst = Fresh.Vertices.Num();
						// (worked out in her file's own frame, as her letters are, and turned back: these points have X and Y
						// the other way, and a triangle moved along X here stood a quarter of a metre ahead of its letter)
						auto Turned = [](const AirHullPack::V3& P) { return FVector(-P.X, -P.Y, P.Z); };
						const AirHullOwn::GroupShape Shape({ -At.X, -At.Y, At.Z }, { -Facing.X, -Facing.Y, Facing.Z }, Mark.Radius, bGroupTriangle);
						const FVector Out = Turned(Shape.Out);
						const FColor White = FLinearColor(FColor::FromHex(TEXT("CECCC0"))).ToFColor(true);
						auto Place = [&](int32 A, int32 B) { return Turned(Shape.Point(A * 0.5 - 1.0, B * 0.25)) + Out * 0.006; };
						for (int32 A = 0; A < 4; ++A)
						{
							for (int32 B = 0; B < 4; ++B)
							{
								Fresh.Quad(Place(A, B), Place(A + 1, B), Place(A + 1, B + 1), Place(A, B + 1), Out, White);
							}
						}
						if (bMarkFit)
						{
							DrapeMark(Fresh, MarkFirst, Turned(Shape.Middle()), Facing, Shape.Reach(), *Raw, MarkSkin);
						}
					}
					else
					{
						const int32 MarkFirst = Fresh.Vertices.Num();
						Fresh.Marking(At, Mark.Radius, What, Facing, Mark.Curve, Hand < 0.0 && (What.EndsWith(TEXT("-FIN")) || What.StartsWith(TEXT("FIN:"))));
						// (the row flyMarkFit: a flat mark laid onto the curve of the skin under it, the model's own faces)
						if (bMarkFit && Mark.Curve <= 0.0)
						{
							DrapeMark(Fresh, MarkFirst, At, Facing, Mark.Radius, *Raw, MarkSkin);
						}
					}
				}
			}
		}
		// (The row flyPlaneGrit: her markings and her number are painted over her skin, and the same smoke and oil have run
		// over them. Every point laid past her file's own (they are her marks: Battle/AirBattle.cpp's SheenOnto goes by
		// the same) takes the dirt of the coat's nearest point under it, the file's own soot with it, and is then dulled
		// a little more. Its finish, the colour's alpha, is kept.)
		if (GritMarks.size() > 0 && GritMarks.size() == static_cast<size_t>(Raw->Points.Num()))
		{
			const AirGrit::Under GritUnder(GritShape, GritRolesNow, GritMarks, GritLaw);
			for (int32 GritK = Raw->Points.Num(); GritK < Fresh.Vertices.Num() && GritK < Fresh.Colors.Num(); ++GritK)
			{
				const FVector& GritAt = Fresh.Vertices[GritK];
				const AirGrit::Mark GritHere = GritUnder.At(-GritAt.X, -GritAt.Y, GritAt.Z);
				if (GritHere.Clean() && GritLaw.Marks <= 0.0)
				{
					continue; // (nothing to lay: the colour is left as it is, to the byte)
				}
				const FLinearColor GritWas(Fresh.Colors[GritK]);
				float GritInk[3] = { GritWas.R, GritWas.G, GritWas.B };
				AirGrit::Paint(GritHere, GritSooty, GritInk);
				AirGrit::Dull(GritLaw, GritInk);
				const uint8 GritFinish = Fresh.Colors[GritK].A;
				Fresh.Colors[GritK] = FLinearColor(GritInk[0], GritInk[1], GritInk[2], 1.0f).ToFColor(true);
				Fresh.Colors[GritK].A = GritFinish;
			}
			// (and the share of her shine each point keeps under its dirt, for the air battle's own finish on her)
			Fresh.GritShine.Reserve(Fresh.Vertices.Num());
			for (int32 GritK = 0; GritK < Fresh.Vertices.Num(); ++GritK)
			{
				if (GritK < Raw->Points.Num())
				{
					Fresh.GritShine.Add(static_cast<float>(AirGrit::ShineKept(GritMarks[static_cast<size_t>(GritK)], Raw->Soot.IsValidIndex(GritK) ? Raw->Soot[GritK] : 0)));
				}
				else
				{
					const FVector& GritAt = Fresh.Vertices[GritK];
					Fresh.GritShine.Add(static_cast<float>(AirGrit::ShineKept(GritUnder.At(-GritAt.X, -GritAt.Y, GritAt.Z), 0)));
				}
			}
		}
		// Its markings: the nation's own on each side of the turret, and a number behind it.
		if (!bFigure && !Raw->bAircraft && !Raw->bPiece && !Raw->bShip)
		{
			// (Canada's tanks wear the flash as Britain's do: the art director's ruling of 26 November 2026, one nation,
			// one mark, and the same on the map as in the battles. The other dominions wear their own roundels.)
			const FString Mark = Tag == TEXT("SOV") ? FString(TEXT("SOV-ARMY")) : Tag == TEXT("USA") ? FString(TEXT("USA-ARMY")) : (Tag == TEXT("UK") || Tag == TEXT("CAN")) ? FString(TEXT("UK-FLASH")) : Tag;
			const int32 Number = 100 + static_cast<int32>(GetTypeHash(Tag) % 500);
			const FBox Bounds(Fresh.Vertices);
			const double TurretUp = Bounds.Max.Z * 0.76, TurretOut = FMath::Max(FMath::Abs(Bounds.Min.Y), Bounds.Max.Y) * 0.56;
			if (Raw->bBattle)
			{
				// (Where the vehicle modeller put them, each side listed: the owner's mark on the turret's sides, and where
				// there is a turret the hull's places carry the number, as the art director asked of the light tank,
				// "the hull keeps only the number". A lorry has no turret and wears the mark on its doors.)
				TGuardValue<uint8> Metal(Fresh.Finish, 128);
				TGuardValue<bool> InDisc(Fresh.bMarkInDisc, true);
				const bool bTurret = Raw->LandMarks.ContainsByPredicate([](const FRaw::FMark& Place) { return Place.Part == TEXT("turret"); });
				for (const FRaw::FMark& Place : Raw->LandMarks)
				{
					if (Place.Tag != TEXT("_"))
					{
						continue;
					}
					// (The places were set on the close mesh. The far mesh the map stands is coarser, and on the medium tank's
					// rounded turret half the mark lay under its skin: each is stood a few centimetres off the place.)
					const FVector Off = Place.Facing.GetSafeNormal() * 0.035;
					if (bTurret && Place.Part != TEXT("turret"))
					{
						Fresh.Numerals(Place.At + Off, Place.Radius * 1.3, Number, Place.Facing);
					}
					else
					{
						Fresh.Marking(Place.At + Off, Place.Radius, Mark, Place.Facing);
					}
				}
			}
			for (const double Hand : { -1.0, 1.0 })
			{
				if (Raw->bBattle)
				{
					break;
				}
				TGuardValue<uint8> Metal(Fresh.Finish, 128);
				TGuardValue<bool> InDisc(Fresh.bMarkInDisc, true); // (a land vehicle's mark keeps inside its disc)
				if (Raw->bMarks)
				{
					// (where the model's maker put them: the mark on the turret's side, the number on the hull's)
					if (Raw->bCross)
					{
						Fresh.Marking(FVector(Raw->Cross.X, Hand * Raw->Cross.Y, Raw->Cross.Z), Raw->CrossSize, Mark, FVector(0.0, Hand, Raw->CrossLean));
					}
					if (Raw->bNumber)
					{
						Fresh.Numerals(FVector(Raw->Number.X, Hand * Raw->Number.Y, Raw->Number.Z), Raw->NumberHigh, Number, FVector(0.0, Hand, Raw->NumberLean));
					}
				}
				else
				{
					Fresh.Marking(FVector(0.15, Hand * TurretOut, TurretUp), 0.22, Mark, FVector(0.0, Hand, 0.1));
					Fresh.Numerals(FVector(0.82, Hand * TurretOut * 0.96, TurretUp), 0.3, Number, FVector(0.0, Hand, 0.12));
				}
			}
		}
		if (!bFigure && !Raw->bAircraft && !Raw->bPiece && !Raw->bBattle && !Raw->bShip)
		{
			Fresh.MarkWear(false, Raw->Roof); // (an aerial is not the top of the tank: the wear is laid by the height of its roof)
		}
		Model = &Painted.Add(Key, MoveTemp(Fresh));
	}
	TGuardValue<uint8> AsPainted(Finish, 255); // (each point keeps what the model says it is made of)
	Stamp(*Model, Where, Metre, Turn);
	return true;
}

void FMiniatureMesh::WarmModels(const TArray<FString>& Nations, int32 CalendarYear, const TMap<FString, FIntVector>& Designs)
{
	if (TheaterSpeed::ModelWarm() == 0)
	{
		WarmQueue.Reset();
		WarmLate.Reset();
		WarmAsked.Reset();
		return;
	}
	// (the name functions read Year and DesignYears, which ShowArmies sets for the month it shows: they are set here for
	// the months asked about and put back as they stood, all within this one call on the game thread)
	struct FYearGuard
	{
		int32 Was;
		TMap<FString, FIntVector> Were;
		FYearGuard() : Was(FMiniatureMesh::Year), Were(FMiniatureMesh::DesignYears) {}
		~FYearGuard()
		{
			FMiniatureMesh::Year = Was;
			FMiniatureMesh::DesignYears = Were;
		}
	} Guard;
	// A file to be read, by the name of its model ("Truck:SOV" is the file Truck): once, and only where there is a file.
	auto Add = [](TArray<FString>& Into, FString Name, bool bSoon)
	{
		int32 Colon = INDEX_NONE;
		if (Name.FindChar(TEXT(':'), Colon))
		{
			Name.LeftInline(Colon);
		}
		if (Name.IsEmpty())
		{
			return;
		}
		if (WarmAsked.Contains(Name))
		{
			// (asked in an earlier month and still waiting: a file wanted soon now moves up)
			if (bSoon && WarmQueue.Remove(Name) + WarmLate.Remove(Name) > 0)
			{
				Into.Add(Name);
			}
			return;
		}
		WarmAsked.Add(Name);
		if (!(Read.Contains(Name + TEXT("|near")) && Read.Contains(Name + TEXT("|far"))) && FPaths::FileExists(ModelPath(Name, OldVehiclesFlag())))
		{
			Into.Add(Name);
		}
	};
	// What a nation's air force, and then its army, would be drawn with in a year, the aircraft first (the biggest files).
	auto Names = [&Add](TArray<FString>& Into, const TArray<FString>& Tags, int32 Y, const TMap<FString, FIntVector>& D, bool bSoon)
	{
		FMiniatureMesh::Year = Y;
		FMiniatureMesh::DesignYears = D;
		for (const FString& Tag : Tags)
		{
			Add(Into, MainFighterOf(Tag), bSoon);
			Add(Into, MainBomberOf(Tag), bSoon);
		}
		for (const FString& Tag : Tags)
		{
			Add(Into, MainTankOf(Tag), bSoon);
			Add(Into, HeavyTankOf(Tag), bSoon);
			Add(Into, MainGunOf(Tag), bSoon);
			Add(Into, MainCarrierOf(Tag), bSoon);
		}
	};
	TMap<FString, FIntVector> NextDesigns = Designs;
	for (TPair<FString, FIntVector>& Each : NextDesigns)
	{
		Each.Value += FIntVector(1, 1, 1);
	}
	// Tier A and B: this view's nations in this year, then in the next (a month's roll ahead). Tier C: the other nations the
	// tables know, the same two years.
	TArray<FString> Others;
	for (const TCHAR* Tag : { TEXT("GER"), TEXT("UK"), TEXT("USA"), TEXT("SOV"), TEXT("FRA"), TEXT("ITA"), TEXT("JAP"), TEXT("POL"), TEXT("AUS"), TEXT("CAN"), TEXT("NZL"), TEXT("SAF"), TEXT("IND"), TEXT("VIC"), TEXT("FFR"), TEXT("JPN"), TEXT("ROM") })
	{
		Others.AddUnique(Tag);
	}
	Others.RemoveAll([&Nations](const FString& Tag) { return Nations.Contains(Tag); });
	TArray<FString> Soon, Later;
	Names(Soon, Nations, CalendarYear, Designs, true);
	Names(Soon, Nations, CalendarYear + 1, NextDesigns, true);
	// (the agents' sculpts, which no name function names: CampaignMapActor.cpp ShowAgents. The caught mark first shows in a
	// month end, the month an agent is first caught. Both files by their exact names: the release-1 Agent* files are not read.)
	Add(Soon, TEXT("AgentReader"), true);
	Add(Soon, TEXT("AgentReaderMark"), true);
	Names(Later, Others, CalendarYear, Designs, false);
	Names(Later, Others, CalendarYear + 1, NextDesigns, false);
	// (what is new goes before what waits from an earlier month)
	WarmQueue.Insert(Soon, 0);
	WarmQueue.Append(Later);
	// (tc.Speed.ModelWarmSea, 25 December 2026) The aircraft only a battle shows, which no table of the map names: the
	// carrier aircraft a sea battle's strikes and covering fighters fly (Battle/SeaBattle.cpp ModelName's list, and every
	// model Battle/SeaShow.cpp names). The first of each kind to come over a fleet was read in the frame that showed it: 92 ms
	// of one frame for a Dauntless off Samar on the Mac, 24 December. Queued once, after the nations' own machines and
	// before the rest; a name with no file of its own is passed over, so one that gets a file later is read with no change
	// here. tests/speed-model-warm-sea.test.ts holds this list to the sea battle's.
	if (!bWarmSea && TheaterSpeed::ModelWarmSea() != 0)
	{
		bWarmSea = true;
		TArray<FString> Carried;
		for (const TCHAR* Each : { TEXT("Wildcat"), TEXT("Hellcat"), TEXT("Seafire"), TEXT("Dauntless"), TEXT("Devastator"), TEXT("Avenger"), TEXT("Kate"), TEXT("Val"), TEXT("Skua"), TEXT("Swordfish") })
		{
			Add(Carried, Each, false);
		}
		WarmQueue.Append(Carried);
		UE_LOG(LogTheater, Display, TEXT("Speed: %d carrier aircraft a sea battle can show are queued to be read ahead (tc.Speed.ModelWarmSea)"), Carried.Num());
	}
	// Tier D, once: every other file of the tables, the aircraft first, and the figures' files. Read last, and only while the
	// models read hold less than tc.Speed.ModelWarmMB.
	if (!bWarmAll && TheaterSpeed::ModelWarmMB() > 0)
	{
		bWarmAll = true;
		TArray<FString> Aircraft, Rest;
		AllModelNames(Aircraft, Rest);
		for (const FString& Name : Aircraft) { Add(WarmLate, Name, false); }
		for (const FString& Name : Rest) { Add(WarmLate, Name, false); }
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(FPaths::ProjectContentDir() / TEXT("Models") / TEXT("*.json")), true, false);
		for (FString& File : Files)
		{
			if (File.StartsWith(TEXT("Rifleman_")) || File.StartsWith(TEXT("Rider_")) || File.StartsWith(TEXT("Pioneer_")))
			{
				File.RemoveFromEnd(TEXT(".json"));
				Add(WarmLate, File, false);
			}
		}
	}
}

void FMiniatureMesh::PumpWarm(float DeltaSeconds)
{
	THEATER_SPEED_SCOPE(ModelsAside);
	// (a file done is put in the table now: two map entries and a few log lines)
	if (WarmRunning.IsValid() && WarmRunning->bDone.load(std::memory_order_acquire))
	{
		AdoptWarm();
	}
	if (TheaterSpeed::ModelWarm() == 0)
	{
		WarmQueue.Reset();
		WarmLate.Reset();
		WarmAsked.Reset();
		return;
	}
	if (WarmRunning.IsValid() || (WarmQueue.IsEmpty() && WarmLate.IsEmpty()))
	{
		return; // (one file at a time)
	}
	// (a long frame before holds the next file back, for at most two frames, so that the queue always finishes)
	if (DeltaSeconds > 0.1f && WarmSkipped < 2)
	{
		++WarmSkipped;
		return;
	}
	WarmSkipped = 0;
	FString Name;
	bool bFound = false;
	while (!bFound && (WarmQueue.Num() > 0 || WarmLate.Num() > 0))
	{
		if (WarmQueue.Num() == 0 && InstalledBytes > static_cast<int64>(TheaterSpeed::ModelWarmMB()) * 1048576)
		{
			WarmLate.Reset(); // (enough held: the files no nation is named for are left until asked)
			break;
		}
		TArray<FString>& From = WarmQueue.Num() > 0 ? WarmQueue : WarmLate;
		Name = From[0];
		From.RemoveAt(0);
		bFound = !(Read.Contains(Name + TEXT("|near")) && Read.Contains(Name + TEXT("|far"))) && !Together.Contains(TogetherKey(Name, false));
	}
	if (!bFound)
	{
		return;
	}
	const bool bOld = OldVehiclesFlag(); // (read here, on the game thread, for the worker)
	const int32 Flat = ModelFlat(); // (and so tc.Speed.ModelFlat)
	const TSharedPtr<FWarmJob, ESPMode::ThreadSafe> Job = MakeShared<FWarmJob, ESPMode::ThreadSafe>();
	Job->Name = Name;
	WarmRunning = Job;
	// (on a thread of its own at the lowest priority, as a fine sheet's modelling is)
	WarmFuture = TheaterSpeed::ModelAside(FMath::Max(TheaterSpeed::QuietModel(), 3), [Job, bOld, Flat]()
	{
		ReadModelFile(Job->Name, bOld, false, Flat, *Job);
		Job->bDone.store(true, std::memory_order_release);
	});
}

bool FMiniatureMesh::WarmFile(const FString& Name)
{
	if ((Read.Contains(Name + TEXT("|near")) && Read.Contains(Name + TEXT("|far"))) || TheaterSpeed::ModelWarm() == 0)
	{
		return true;
	}
	if (WarmRunning.IsValid() && WarmRunning->Name == Name)
	{
		return false; // (being read now)
	}
	if (const TSharedPtr<FTogether, ESPMode::ThreadSafe>* One = Together.Find(TogetherKey(Name, false)))
	{
		if (!(*One)->Done.IsReady())
		{
			return false; // (being read now, with others)
		}
		AdoptTogether(Name, false);
		return true;
	}
	if (WarmQueue.Num() > 0 && WarmQueue[0] == Name)
	{
		return false; // (the next)
	}
	if (!FPaths::FileExists(ModelPath(Name, OldVehiclesFlag())))
	{
		return true;
	}
	WarmQueue.Remove(Name);
	WarmLate.Remove(Name);
	WarmQueue.Insert(Name, 0);
	WarmAsked.Add(Name);
	return false;
}

void FMiniatureMesh::StopWarm()
{
	WarmQueue.Reset();
	WarmLate.Reset();
	WarmAsked.Reset();
	WarmSkipped = 0;
	bWarmAll = false; // (a table begun again queues the rest again; what is read is not read twice)
	bWarmSea = false;
	if (WarmFuture.IsValid())
	{
		WarmFuture.Wait(); // (the file in flight is read to its end; what it read is dropped, and read again if asked)
	}
	WarmFuture = TFuture<void>();
	WarmRunning.Reset();
	for (const TPair<FString, TSharedPtr<FTogether, ESPMode::ThreadSafe>>& Each : Together)
	{
		Each.Value->Done.Wait();
	}
	Together.Reset();
}

bool FMiniatureMesh::HasFile(const FString& Name)
{
	return FPaths::FileExists(ModelPath(Name, OldVehiclesFlag()));
}

int32 FMiniatureMesh::ReadTogether(const TArray<FString>& Names, bool bTorpedo)
{
	TArray<TSharedPtr<FTogether, ESPMode::ThreadSafe>> Jobs;
	const FString Load = bTorpedo ? TEXT("|torpedo") : TEXT("");
	for (const FString& Name : Names)
	{
		const FString Key = TogetherKey(Name, bTorpedo);
		if (Name.IsEmpty() || Together.Contains(Key) || (Read.Contains(Name + TEXT("|near") + Load) && Read.Contains(Name + TEXT("|far") + Load))
			|| (!bTorpedo && WarmRunning.IsValid() && WarmRunning->Name == Name) || !HasFile(Name))
		{
			continue;
		}
		const TSharedPtr<FTogether, ESPMode::ThreadSafe> One = MakeShared<FTogether, ESPMode::ThreadSafe>();
		One->Job.Name = Name;
		One->Done = One->Promise.GetFuture();
		Together.Add(Key, One);
		Jobs.Add(One);
	}
	ReadOnThreads(Jobs, bTorpedo, true);
	return Jobs.Num();
}

bool FMiniatureMesh::ReadFar(const TArray<FString>& Names)
{
	if (TheaterSpeed::ModelWarm() == 0)
	{
		return true; // (nothing is read ahead: the frame that builds them reads them, as WarmFile has it)
	}
	bool bAll = true;
	TArray<TSharedPtr<FTogether, ESPMode::ThreadSafe>> Jobs;
	for (const FString& Name : Names)
	{
		if (Read.Contains(Name + TEXT("|far")))
		{
			continue;
		}
		const FString Key = Name + TEXT("|far alone"); // (kept apart from TogetherKey's, which are whole)
		if (const TSharedPtr<FTogether, ESPMode::ThreadSafe>* Asked = Together.Find(Key))
		{
			const TSharedPtr<FTogether, ESPMode::ThreadSafe> One = *Asked;
			if (!One->Done.IsReady())
			{
				bAll = false;
				continue;
			}
			Together.Remove(Key);
			InstallRaw(Name, false, One->Job, false, true);
			UE_LOG(LogTheater, Display, TEXT("Speed: model %s read aside in %.0f ms, its plain form alone"), *Name, One->Job.Seconds * 1000.0);
			continue;
		}
		if (!HasFile(Name))
		{
			continue;
		}
		const TSharedPtr<FTogether, ESPMode::ThreadSafe> One = MakeShared<FTogether, ESPMode::ThreadSafe>();
		One->Job.Name = Name;
		One->Done = One->Promise.GetFuture();
		Together.Add(Key, One);
		Jobs.Add(One);
		bAll = false;
	}
	ReadOnThreads(Jobs, false, false);
	return bAll;
}

void FMiniatureMesh::Stamp(const FMiniatureMesh& Model, const FVector& Where, double Scale, double Turn)
{
	const double Cos = FMath::Cos(FMath::DegreesToRadians(Turn)), Sin = FMath::Sin(FMath::DegreesToRadians(Turn));
	const int32 First = Vertices.Num();
	Vertices.Reserve(First + Model.Vertices.Num());
	Normals.Reserve(First + Model.Vertices.Num());
	Colors.Reserve(First + Model.Vertices.Num());
	for (int32 K = 0; K < Model.Vertices.Num(); ++K)
	{
		const FVector V = Model.Vertices[K], N = Model.Normals[K];
		Vertices.Add(Where + FVector(V.X * Cos - V.Y * Sin, V.X * Sin + V.Y * Cos, V.Z) * Scale);
		Normals.Add(FVector(N.X * Cos - N.Y * Sin, N.X * Sin + N.Y * Cos, N.Z));
		Colors.Add(Finish != 255 ? FColor(Model.Colors[K].R, Model.Colors[K].G, Model.Colors[K].B, Finish) : Model.Colors[K]);
	}
	Triangles.Reserve(Triangles.Num() + Model.Triangles.Num());
	for (const int32 Index : Model.Triangles)
	{
		Triangles.Add(First + Index);
	}
	// (the row flyPlaneGrit: a dirtied aircraft's shine comes with her, where this mesh holds her alone)
	if (Model.GritShine.Num() > 0 && Model.GritShine.Num() == Model.Vertices.Num() && GritShine.Num() == First)
	{
		GritShine.Append(Model.GritShine);
	}
	// (Release 2, funnel smoke: where the model's funnels end comes with it. Only a ship has any.)
	for (const FVector& FunnelTop : Model.FunnelTops)
	{
		FunnelTops.Add(Where + FVector(FunnelTop.X * Cos - FunnelTop.Y * Sin, FunnelTop.X * Sin + FunnelTop.Y * Cos, FunnelTop.Z) * Scale);
	}
	// (an aircraft's numbers, for a battle that gives each of them her own)
	for (const FNumberAt& Each : Model.Numbers)
	{
		const FVector V = Each.Where, N = Each.Facing;
		Numbers.Add(FNumberAt{ First + Each.First, First + Each.End, Where + FVector(V.X * Cos - V.Y * Sin, V.X * Sin + V.Y * Cos, V.Z) * Scale,
			FVector(N.X * Cos - N.Y * Sin, N.X * Sin + N.Y * Cos, N.Z), Each.High * Scale });
	}
}

// ---------------------------------------------------------------------------- ships and aircraft

void FMiniatureMesh::Slab(const FVector& Where, double Scale, double Turn, const TArray<FVector2D>& Outline, double Foot, double Top, const FLinearColor& Colour)
{
	const FPlacing P(Where, Scale, Turn);
	const FColor Paint = Colour.ToFColor(true);
	const int32 Count = Outline.Num();
	FVector2D Middle = FVector2D::ZeroVector;
	for (const FVector2D& Point : Outline)
	{
		Middle += Point / Count;
	}
	// The top and the underside, each a fan round the middle; then the sides.
	for (int32 Layer = 0; Layer < 2; ++Layer)
	{
		const double Height = Layer ? Top : Foot;
		const FVector Out = Layer ? FVector::UpVector : -FVector::UpVector;
		const int32 Centre = Add(P.At(Middle.X, Middle.Y, Height), Out, Paint);
		TArray<int32> Rim;
		for (const FVector2D& Point : Outline)
		{
			Rim.Add(Add(P.At(Point.X, Point.Y, Height), Out, Paint));
		}
		for (int32 K = 0; K < Count; ++K)
		{
			Face(Centre, Rim[K], Rim[(K + 1) % Count], Out);
		}
	}
	for (int32 K = 0; K < Count; ++K)
	{
		const FVector2D A = Outline[K], B = Outline[(K + 1) % Count];
		const FVector LowA = P.At(A.X, A.Y, Foot), LowB = P.At(B.X, B.Y, Foot), HighA = P.At(A.X, A.Y, Top), HighB = P.At(B.X, B.Y, Top);
		const FVector Out = ((LowA + LowB) * 0.5 - P.At(Middle.X, Middle.Y, Foot)).GetSafeNormal2D();
		Quad(LowA, LowB, HighB, HighA, Out, Paint);
	}
}

namespace
{
	/** The plan of a ship's hull, a unit long: a pointed bow, full amidships, a squared stern. */
	TArray<FVector2D> HullPlan(double Beam)
	{
		return { { 0.5, 0.0 }, { 0.3, Beam * 0.42 }, { 0.05, Beam * 0.5 }, { -0.38, Beam * 0.46 }, { -0.5, Beam * 0.3 },
			{ -0.5, -Beam * 0.3 }, { -0.38, -Beam * 0.46 }, { 0.05, -Beam * 0.5 }, { 0.3, -Beam * 0.42 } };
	}
	const FLinearColor DeckPlanks = FLinearColor(FColor::FromHex(TEXT("8E7B5A")));
}

void FMiniatureMesh::Battleship(const FVector& Where, double Length, const FLinearColor& Nation, double Turn)
{
	const FPlacing P(Where, Length, Turn);
	const FLinearColor Hull = Moulded(Nation, 0.78f), Upper = Moulded(Nation, 0.92f);
	Slab(Where, Length, Turn, HullPlan(0.17), 0.0, 0.07, Hull);
	Slab(Where, Length, Turn, HullPlan(0.13), 0.07, 0.078, DeckPlanks);
	// The citadel amidships: bridge, funnels, a mast; and the big guns, two turrets forward and one aft.
	Box(P.At(0.0, 0.0, 0.11), FVector(0.26, 0.1, 0.07) * Length, Upper, Turn);
	Box(P.At(0.07, 0.0, 0.18), FVector(0.08, 0.07, 0.08) * Length, Upper, Turn);
	Pillar(P.At(-0.02, 0.0, 0.14), 0.03 * Length, 0.026 * Length, 0.1 * Length, Gunmetal, 8);
	Pillar(P.At(-0.09, 0.0, 0.14), 0.026 * Length, 0.022 * Length, 0.08 * Length, Gunmetal, 8);
	Rod(P.At(0.07, 0.0, 0.2), P.At(0.07, 0.0, 0.34), 0.006 * Length, Gunmetal, 5);
	for (const double Along : { 0.3, 0.2, -0.26 })
	{
		const double Up = Along == 0.2 ? 0.105 : 0.08;
		const double Fore = Along > 0.0 ? 1.0 : -1.0;
		Pillar(P.At(Along, 0.0, Up - 0.002), 0.045 * Length, 0.04 * Length, 0.03 * Length, Upper, 8);
		for (const double Side : { -0.014, 0.014 })
		{
			Rod(P.At(Along + Fore * 0.03, Side, Up + 0.016), P.At(Along + Fore * 0.13, Side, Up + 0.022), 0.006 * Length, Gunmetal, 5);
		}
	}
}

void FMiniatureMesh::Cruiser(const FVector& Where, double Length, const FLinearColor& Nation, double Turn)
{
	const FPlacing P(Where, Length, Turn);
	const FLinearColor Hull = Moulded(Nation, 0.78f), Upper = Moulded(Nation, 0.92f);
	Slab(Where, Length, Turn, HullPlan(0.13), 0.0, 0.06, Hull);
	Box(P.At(0.02, 0.0, 0.095), FVector(0.22, 0.075, 0.07) * Length, Upper, Turn);
	Box(P.At(0.09, 0.0, 0.16), FVector(0.06, 0.055, 0.06) * Length, Upper, Turn);
	for (const double Along : { 0.0, -0.08 })
	{
		Pillar(P.At(Along, 0.0, 0.13), 0.024 * Length, 0.02 * Length, 0.09 * Length, Gunmetal, 8);
	}
	for (const double Along : { 0.27, -0.27 })
	{
		const double Fore = Along > 0.0 ? 1.0 : -1.0;
		Pillar(P.At(Along, 0.0, 0.06), 0.034 * Length, 0.03 * Length, 0.026 * Length, Upper, 8);
		Rod(P.At(Along + Fore * 0.02, 0.0, 0.076), P.At(Along + Fore * 0.11, 0.0, 0.082), 0.006 * Length, Gunmetal, 5);
	}
}

void FMiniatureMesh::Destroyer(const FVector& Where, double Length, const FLinearColor& Nation, double Turn)
{
	const FPlacing P(Where, Length, Turn);
	const FLinearColor Hull = Moulded(Nation, 0.78f), Upper = Moulded(Nation, 0.92f);
	Slab(Where, Length, Turn, HullPlan(0.12), 0.0, 0.055, Hull);
	Box(P.At(0.12, 0.0, 0.09), FVector(0.14, 0.07, 0.07) * Length, Upper, Turn);
	Pillar(P.At(-0.03, 0.0, 0.055), 0.03 * Length, 0.024 * Length, 0.1 * Length, Gunmetal, 8);
	Pillar(P.At(-0.15, 0.0, 0.055), 0.026 * Length, 0.02 * Length, 0.08 * Length, Gunmetal, 8);
	Rod(P.At(0.3, 0.0, 0.07), P.At(0.4, 0.0, 0.08), 0.008 * Length, Gunmetal, 5);
	Rod(P.At(-0.32, 0.0, 0.07), P.At(-0.42, 0.0, 0.08), 0.008 * Length, Gunmetal, 5);
}

void FMiniatureMesh::Carrier(const FVector& Where, double Length, const FLinearColor& Nation, double Turn)
{
	const FPlacing P(Where, Length, Turn);
	const FLinearColor Hull = Moulded(Nation, 0.78f), Upper = Moulded(Nation, 0.92f);
	Slab(Where, Length, Turn, HullPlan(0.16), 0.0, 0.085, Hull);
	// The flight deck, wider and longer than the hull under it, and the island to one side.
	Slab(Where, Length, Turn, { { 0.5, 0.07 }, { 0.5, -0.07 }, { -0.5, -0.085 }, { -0.5, 0.085 } }, 0.085, 0.1, DeckPlanks);
	Box(P.At(0.06, 0.075, 0.14), FVector(0.14, 0.035, 0.08) * Length, Upper, Turn);
	Pillar(P.At(0.01, 0.075, 0.18), 0.02 * Length, 0.018 * Length, 0.06 * Length, Gunmetal, 8);
	Box(P.At(0.0, 0.0, 0.101), FVector(0.86, 0.008, 0.002) * Length, FLinearColor(FColor::FromHex(TEXT("E8E2CE"))), Turn); // the centre line
}

void FMiniatureMesh::Submarine(const FVector& Where, double Length, const FLinearColor& Nation, double Turn)
{
	const FPlacing P(Where, Length, Turn);
	const FLinearColor Hull = Moulded(Nation, 0.6f);
	// Awash: a long low hull, the conning tower, and a gun on the casing.
	Slab(Where, Length, Turn, HullPlan(0.11), 0.0, 0.035, Hull);
	Box(P.At(0.03, 0.0, 0.075), FVector(0.14, 0.05, 0.08) * Length, Hull, Turn);
	Rod(P.At(0.05, 0.0, 0.11), P.At(0.05, 0.0, 0.2), 0.006 * Length, Gunmetal, 5);
	Rod(P.At(0.2, 0.0, 0.05), P.At(0.28, 0.0, 0.06), 0.008 * Length, Gunmetal, 5);
}

void FMiniatureMesh::WingMarking(const FVector& Where, double Radius, const FString& TagAsked, double Turn)
{
	// (One look for the whole war: a mark is drawn as the one mark its nation's machines wear, where the art
	// director's table says so. The American star in its disc is drawn as the star and bar, with no red centre,
	// on every machine and in every year: the mark of the B-17 Brian approved. The German cross is drawn at its real
	// proportions, on aircraft, tanks and the map's pieces alike: see the GER-BALKEN branch. The British roundel is
	// drawn with its rings at their real sizes: see the UK-RAF-A and UK-RAF-A1 branches. See UnitTable::OneLook.)
	const FString Tag = UnitTable::OneLookMark(TagAsked);
	auto Paint = [](const TCHAR* Hex) { return FLinearColor(FColor::FromHex(Hex)); };
	const FLinearColor White = Paint(TEXT("F2F0E8")), Red = Paint(TEXT("C8102E")), Blue = Paint(TEXT("1F3A93")), Black = Paint(TEXT("141414")),
		Yellow = Paint(TEXT("F2C200")), Green = Paint(TEXT("1E8A44")), Orange = Paint(TEXT("F47B20"));
	// Each layer lies a hair above the one before, so they do not fight for the same place.
	int32 Layer = 0;
	const double Hair = Radius * 0.012;
	auto Disc = [&](double Size, const FLinearColor& Colour)
	{
		TArray<FVector2D> Outline;
		for (int32 K = 0; K < 18; ++K)
		{
			Outline.Add(FVector2D(FMath::Cos(K * UE_DOUBLE_TWO_PI / 18.0), FMath::Sin(K * UE_DOUBLE_TWO_PI / 18.0)) * Size);
		}
		Slab(Where, Radius, Turn, Outline, Layer * Hair / Radius, (Layer + 1) * Hair / Radius, Colour);
		++Layer;
	};
	auto Star = [&](double Size, const FLinearColor& Colour, int32 Points = 5, double Inner = 0.4)
	{
		TArray<FVector2D> Outline;
		for (int32 K = 0; K < Points * 2; ++K)
		{
			const double Angle = K * UE_DOUBLE_PI / Points, R = (K % 2 ? Size * Inner : Size);
			Outline.Add(FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * R);
		}
		Slab(Where, Radius, Turn, Outline, Layer * Hair / Radius, (Layer + 1) * Hair / Radius, Colour);
		++Layer;
	};
	auto Bar = [&](double X0, double Y0, double X1, double Y1, const FLinearColor& Colour)
	{
		Slab(Where, Radius, Turn, { { X0, Y0 }, { X1, Y0 }, { X1, Y1 }, { X0, Y1 } }, Layer * Hair / Radius, (Layer + 1) * Hair / Radius, Colour);
	};
	auto Cross = [&](double Arm, double HalfWidth, const FLinearColor& Colour)
	{
		Bar(-Arm, -HalfWidth, Arm, HalfWidth, Colour);
		Bar(-HalfWidth, -Arm, HalfWidth, Arm, Colour);
		++Layer;
	};
	auto Rings = [&](const FLinearColor& Outer, const FLinearColor& Middle, const FLinearColor& Centre)
	{
		Disc(1.0, Outer);
		Disc(0.66, Middle);
		Disc(0.33, Centre);
	};

	// (Brian, 18 November 2026: "have the country logo show on the tanks and planes just like the major nations". The
	// art director's table gives thirty-five countries a mark of their own in layers, bottom first; it is painted
	// here, so it shows wherever a mark is: a tank's turret, a lorry's door, a wing, a fuselage. The marks drawn by
	// hand below are the twenty-five the game had; none of those is in the table's list.)
	if (Tag.StartsWith(TEXT("FIN:")))
	{
		// (The rudder's stripes of the country named after the colon, from the art director's table: side by side from
		// the leading edge, which is toward +Y here as the British flash's red is, or one over another from the top.
		// A flash a little taller than it is long, as the British one.)
		bool bUpright = true;
		TArray<FLinearColor> Bands;
		if (UnitTable::Fin(Tag.Mid(4), bUpright, Bands))
		{
			const int32 Count = Bands.Num();
			for (int32 K = 0; K < Count; ++K)
			{
				if (bUpright)
				{
					Bar(-0.75, 1.0 - 2.0 * (K + 1) / Count, 0.75, 1.0 - 2.0 * K / Count, Bands[K]);
				}
				else
				{
					Bar(0.75 - 1.5 * (K + 1) / Count, -1.0, 0.75 - 1.5 * K / Count, 1.0, Bands[K]);
				}
			}
			++Layer;
		}
	}
	else if (const TArray<UnitTable::FInsigniaLayer> Own = UnitTable::Insignia(Tag); Own.Num() > 0)
	{
		bool bAnyDrawn = false;
		FLinearColor LastDrawn = FLinearColor::Black;
		for (int32 Index = 0; Index < Own.Num(); ++Index)
		{
			const UnitTable::FInsigniaLayer& One = Own[Index];
			// (on a land vehicle a mark keeps inside its disc: New Zealand's white side bars are for aircraft, and on a
			// tank they overhung the turret's edge. A layer left out takes no place in the stack.)
			if (bMarkInDisc && One.Shape == UnitTable::FInsigniaLayer::EShape::Bar
				&& FMath::Max(FMath::Max(FMath::Abs(One.Up0), FMath::Abs(One.Up1)), FMath::Max(FMath::Abs(One.Across0), FMath::Abs(One.Across1))) > 1.001)
			{
				continue;
			}
			// (The art director, 21:59Z the same day: neighbouring layers of one colour lie at one height. A mark of
			// many small pieces, each a hair above the last, stood centimetres off the skin and broke apart seen from
			// the side. It is the layer last DRAWN that counts: New Zealand's white middle came after two white bars
			// that a tank leaves out, was laid at the blue disc's own height, and the two fought.)
			if (bAnyDrawn && Layer > 0 && One.Colour.Equals(LastDrawn))
			{
				--Layer;
			}
			bAnyDrawn = true;
			LastDrawn = One.Colour;
			switch (One.Shape)
			{
			case UnitTable::FInsigniaLayer::EShape::Ring:
				if (One.Inner <= 0.0)
				{
					Disc(One.Outer, One.Colour);
				}
				else
				{
					// (a true ring, open in the middle: eighteen four-sided pieces on the one layer)
					for (int32 K = 0; K < 18; ++K)
					{
						const FVector2D A(FMath::Cos(K * UE_DOUBLE_TWO_PI / 18.0), FMath::Sin(K * UE_DOUBLE_TWO_PI / 18.0)),
							B(FMath::Cos((K + 1) * UE_DOUBLE_TWO_PI / 18.0), FMath::Sin((K + 1) * UE_DOUBLE_TWO_PI / 18.0));
						Slab(Where, Radius, Turn, { A * One.Inner, A * One.Outer, B * One.Outer, B * One.Inner }, Layer * Hair / Radius, (Layer + 1) * Hair / Radius, One.Colour);
					}
					++Layer;
				}
				break;
			case UnitTable::FInsigniaLayer::EShape::Triangle:
			{
				// (X is up the mark and Y along it: a point straight up is at X; the table turns it in degrees)
				TArray<FVector2D> Outline;
				for (int32 K = 0; K < 3; ++K)
				{
					const double Angle = FMath::DegreesToRadians(One.Turn) + K * UE_DOUBLE_TWO_PI / 3.0;
					Outline.Add(FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * One.Outer);
				}
				Slab(Where, Radius, Turn, Outline, Layer * Hair / Radius, (Layer + 1) * Hair / Radius, One.Colour);
				++Layer;
				break;
			}
			case UnitTable::FInsigniaLayer::EShape::Star:
				Star(One.Outer, One.Colour, One.Points, One.Inner);
				break;
			case UnitTable::FInsigniaLayer::EShape::Bar:
				Bar(One.Up0, One.Across0, One.Up1, One.Across1, One.Colour);
				++Layer;
				break;
			}
		}
	}
	else if (Tag == TEXT("UK") || Tag == TEXT("CAN") || Tag == TEXT("AUS") || Tag == TEXT("NZL") || Tag == TEXT("SAF") || Tag == TEXT("IND"))
	{
		Rings(Blue, White, Red);
	}
	else if (Tag == TEXT("FRA") || Tag == TEXT("VIC") || Tag == TEXT("FFR"))
	{
		Rings(Red, White, Blue);
	}
	else if (Tag == TEXT("USA"))
	{
		Disc(1.0, Paint(TEXT("1B2A5C")));
		Star(0.95, White);
		Disc(0.2, Red); // the red centre, carried until the spring of 1942
	}
	else if (Tag == TEXT("USA-ARMY"))
	{
		Star(1.0, White); // the plain white star of the army's vehicles
	}
	else if (Tag == TEXT("UK-FLASH"))
	{
		// The red, white and red recognition flash of British tanks.
		Bar(-0.62, -1.0, 0.62, -0.34, Red);
		Bar(-0.62, -0.34, 0.62, 0.34, White);
		Bar(-0.62, 0.34, 0.62, 1.0, Red);
		++Layer;
	}
	else if (Tag == TEXT("USA-BAR"))
	{
		// The star and bar carried from 1943: a white star on a blue disc, a white bar each side, edged in blue.
		const FLinearColor Navy = Paint(TEXT("1B2A5C"));
		Bar(-0.3, -2.05, 0.3, 2.05, Navy);
		++Layer;
		Bar(-0.24, -1.98, 0.24, 1.98, White);
		++Layer;
		Disc(1.0, Navy);
		Star(0.95, White);
	}
	else if (Tag == TEXT("UK-A1"))
	{
		// The fuselage roundel of 1940, with its yellow outer ring.
		Disc(1.0, Yellow);
		Disc(0.8, Blue);
		Disc(0.52, White);
		Disc(0.26, Red);
	}
	else if (Tag == TEXT("UK-B"))
	{
		// The roundel of the upper wings: red on blue, with no white to catch the eye from above.
		Disc(1.0, Blue);
		Disc(0.42, Red);
	}
	else if (Tag == TEXT("UK-RAF-A"))
	{
		// The plain British roundel with its rings at their real sizes: red, white and blue across as one, three and
		// five, so the white is three fifths of the whole and the red centre one fifth (the art director, 27 November
		// 2026; the UK branch above draws it in thirds, with a red centre two thirds too wide). No file carries this
		// mark: with one look on, the table draws it wherever UK or CAN is asked for.
		Disc(1.0, Blue);
		Disc(0.6, White);
		Disc(0.2, Red);
	}
	else if (Tag == TEXT("UK-RAF-A1"))
	{
		// The fuselage roundel with its yellow outer ring, at its real sizes: red, white, blue and yellow across as
		// one, three, five and seven (UK-A1 above has the yellow ring too thin and the red centre near twice too
		// wide). No file carries this mark: with one look on, the table draws it wherever UK-A1 is asked for.
		Disc(1.0, Yellow);
		Disc(0.714, Blue);
		Disc(0.429, White);
		Disc(0.143, Red);
	}
	else if (Tag == TEXT("UK-FIN"))
	{
		// The fin flash: red toward the nose, white, blue.
		Bar(-0.75, -1.0, 0.75, -0.34, Blue);
		Bar(-0.75, -0.34, 0.75, 0.34, White);
		Bar(-0.75, 0.34, 0.75, 1.0, Red);
		++Layer;
	}
	else if (Tag == TEXT("WHITE-DISC"))
	{
		Disc(1.0, White); // the plain white disc painted on tanks for friendly aircraft to see
	}
	else if (Tag == TEXT("SOV-ARMY"))
	{
		Star(1.0, Paint(TEXT("B01818")));
	}
	else if (Tag == TEXT("SOV"))
	{
		Star(1.0, White);
		Star(0.8, Paint(TEXT("CC0000")));
	}
	else if (Tag == TEXT("JAP-PLAIN"))
	{
		Disc(1.0, Paint(TEXT("BC002D"))); // the sun disc with no white edge, as on the pale grey fighters
	}
	else if (Tag == TEXT("JAP") || Tag == TEXT("JPN"))
	{
		Disc(1.0, White);
		Disc(0.84, Paint(TEXT("BC002D")));
	}
	else if (Tag == TEXT("GER"))
	{
		// The straight-armed cross: black, edged in white.
		Cross(1.0, 0.36, White);
		Cross(0.94, 0.19, Black);
	}
	else if (Tag == TEXT("GER-BALKEN"))
	{
		// The straight-armed cross at its real proportions (Brian, 26 November 2026: "the german logo is wrong on the
		// FW-190"; the art director, 27 November): black bars a quarter of its length wide, white an eighth of its
		// length each side, a thin black edge a thirty-second of its length outside the white, and nothing across an
		// arm's end. No file carries this mark: with one look on, the table draws it wherever GER is asked for.
		Cross(1.0, 0.5625, Black);
		Cross(1.0, 0.5, White);
		Cross(1.0, 0.25, Black);
	}
	else if (Tag == TEXT("ITA"))
	{
		Rings(Red, White, Green);
	}
	else if (Tag == TEXT("POL"))
	{
		// The chequer: red and white squares, edged the other way about.
		Bar(-1.0, -1.0, 1.0, 1.0, White);
		++Layer;
		Bar(-1.0, -1.0, 0.0, 0.0, Red);
		Bar(0.0, 0.0, 1.0, 1.0, Red);
		++Layer;
	}
	else if (Tag == TEXT("BEL")) Rings(Red, Yellow, Black);
	else if (Tag == TEXT("NED"))
	{
		Rings(Red, White, Blue);
		Disc(0.16, Orange);
	}
	else if (Tag == TEXT("ROM")) Rings(Red, Yellow, Blue);
	else if (Tag == TEXT("YUG")) Rings(Blue, White, Red);
	else if (Tag == TEXT("GRE")) Rings(Paint(TEXT("0D5EAF")), White, Paint(TEXT("0D5EAF")));
	else if (Tag == TEXT("ESP")) Rings(Red, Yellow, Red);
	else if (Tag == TEXT("HUN")) Rings(Red, White, Green);
	else if (Tag == TEXT("BUL")) Rings(Red, Green, White);
	else if (Tag == TEXT("NOR")) Rings(Red, White, Blue);
	else if (Tag == TEXT("DEN")) Rings(Red, White, Red);
	else if (Tag == TEXT("SWE"))
	{
		Disc(1.0, Yellow);
		Disc(0.82, Paint(TEXT("006AA7")));
	}
	else if (Tag == TEXT("FIN"))
	{
		Disc(1.0, White);
		Disc(0.7, Paint(TEXT("003580")));
		Disc(0.4, White);
	}
	else if (Tag == TEXT("SUI"))
	{
		Disc(1.0, Paint(TEXT("DA291C")));
		Cross(0.62, 0.19, White);
	}
	else if (Tag == TEXT("POR"))
	{
		Disc(1.0, White);
		Cross(0.8, 0.2, Red);
	}
	else if (Tag == TEXT("TUR"))
	{
		Disc(1.0, White);
		Disc(0.8, Paint(TEXT("E30A17")));
	}
	else if (Tag == TEXT("CHN") || Tag == TEXT("CHI"))
	{
		Disc(1.0, Paint(TEXT("0A1C8C")));
		Star(0.82, White, 12, 0.6);
	}
	else if (Tag == TEXT("IRL")) Rings(Green, White, Orange);
	else if (const TArray<FLinearColor> Ring = UnitTable::Ring(Tag); Ring.Num() >= 2)
	{
		// (Rulings 78 and 79: a country with no marking drawn wears a plain ring of two or three of its flag's
		// colours, from the art director's table, where twenty-seven wore one white disc with a grey middle.)
		Rings(Ring[0], Ring[1], Ring.Num() > 2 ? Ring[2] : Ring[0]);
	}
	else
	{
		Disc(1.0, White);
		Disc(0.6, Paint(TEXT("8A8A8A")));
	}
}

void FMiniatureMesh::Aeroplane(const FVector& Where, double Span, bool bBomber, const FLinearColor& Nation, const FString& Tag, double Turn)
{
	const FPlacing P(Where, Span, Turn);
	const FLinearColor Paintwork = Moulded(Nation, 0.86f), Under = Moulded(Nation, 0.6f);
	const double Body = bBomber ? 0.085 : 0.07, Long = bBomber ? 0.78 : 0.68;
	// The fuselage, tapering to the tail; the wing; tailplane and fin; a canopy; and the engines.
	Rod(P.At(Long * 0.42, 0.0, 0.0), P.At(-Long * 0.1, 0.0, 0.0), Body * Span, Paintwork, 8);
	Rod(P.At(-Long * 0.1, 0.0, 0.0), P.At(-Long * 0.58, 0.0, 0.02), Body * 0.55 * Span, Paintwork, 8);
	Slab(Where, Span, Turn, { { 0.16, 0.0 }, { 0.1, 0.5 }, { -0.02, 0.5 }, { -0.1, 0.0 }, { -0.02, -0.5 }, { 0.1, -0.5 } }, -0.012, 0.012, Under);
	Slab(Where, Span, Turn, { { -Long * 0.44, 0.0 }, { -Long * 0.48, 0.19 }, { -Long * 0.58, 0.19 }, { -Long * 0.6, 0.0 }, { -Long * 0.58, -0.19 }, { -Long * 0.48, -0.19 } }, 0.012, 0.03, Under);
	Box(P.At(-Long * 0.52, 0.0, 0.1), FVector(0.14, 0.012, 0.15) * Span, Paintwork, Turn);
	Ball(P.At(Long * 0.12, 0.0, Body * 0.9), FVector(0.2, 0.09, 0.08) * Span, FLinearColor(FColor::FromHex(TEXT("9FB6C4"))), 4, 8);
	// The nation's marking on each wing, and smaller on the fin.
	for (const double Side : { -0.34, 0.34 })
	{
		WingMarking(P.At(0.035, Side, 0.0125), 0.1 * Span, Tag, Turn);
	}
	if (bBomber)
	{
		for (const double Side : { -0.2, 0.2 })
		{
			Rod(P.At(0.24, Side, 0.0), P.At(0.02, Side, 0.0), 0.05 * Span, Paintwork, 7);
			Rod(P.At(0.245, Side, 0.0), P.At(0.25, Side, 0.0), 0.12 * Span, Gunmetal, 10); // the airscrew, as a disc
		}
	}
	else
	{
		Rod(P.At(Long * 0.425, 0.0, 0.0), P.At(Long * 0.43, 0.0, 0.0), 0.15 * Span, Gunmetal, 10);
	}
}

namespace
{
	/** The three kinds of ship most worth showing of a fleet: the big ships first. */
	TArray<const TCHAR*> FleetShown(int32 Battleships, int32 Carriers, int32 Cruisers, int32 Destroyers, int32 Submarines)
	{
		TArray<const TCHAR*> Show;
		if (Battleships > 0) Show.Add(TEXT("Battleship:"));
		if (Carriers > 0) Show.Add(TEXT("Carrier:"));
		if (Cruisers > 0) Show.Add(TEXT("Cruiser:"));
		if (Destroyers > 0) Show.Add(TEXT("Destroyer:"));
		if (Submarines > 0) Show.Add(TEXT("Submarine:"));
		Show.SetNum(FMath::Min(Show.Num(), 3));
		if (Show.Num() == 1 && Submarines > 0)
		{
			Show.Add(TEXT("Submarine:")); // a submarine arm is a pack of boats
		}
		return Show;
	}
}

FString FMiniatureMesh::TrueShipsSay(int32 Battleships, int32 Carriers, int32 Cruisers, int32 Destroyers, int32 Submarines, const FString& Tag)
{
	return TrueShipsWanted() ? TrueShipsSay(FleetShown(Battleships, Carriers, Cruisers, Destroyers, Submarines), Tag) : FString();
}

bool FMiniatureMesh::MakeTrueShip(int32 Battleships, int32 Carriers, int32 Cruisers, int32 Destroyers, int32 Submarines, const FString& Tag)
{
	return TrueShipsWanted() && MakeTrueShip(FleetShown(Battleships, Carriers, Cruisers, Destroyers, Submarines), Tag);
}

FString FMiniatureMesh::FleetLook(int32 Battleships, int32 Carriers, int32 Cruisers, int32 Destroyers, int32 Submarines, const FString& Tag)
{
	FString Look;
	for (const TCHAR* Kind : FleetShown(Battleships, Carriers, Cruisers, Destroyers, Submarines))
	{
		Look += Kind;
	}
	// (whose ships, and all that Vehicle and Sculpted keep a ship's model by, so that ships painted anew are never taken for the old ones)
	return Look + FString::Printf(TEXT("%s|%d|%d%d%d%d%d"), *Tag, UnitTable::MarkEra(Tag), UnitTable::OneLook() ? 1 : 0, UnitTable::CloseMarks() ? 1 : 0,
		bOldPieces ? 1 : 0, bCodeBuilt ? 1 : 0, bTorpedoLoad ? 1 : 0) + FString(UTF8_TO_TCHAR(ShipPaintCore::KeyOf(ShipPaint).c_str()))
		+ TrueShipsSay(Battleships, Carriers, Cruisers, Destroyers, Submarines, Tag); // (and whether they are the sea battles' own: tc.Map.TrueShips)
}

void FMiniatureMesh::Fleet(int32 Battleships, int32 Carriers, int32 Cruisers, int32 Destroyers, int32 Submarines, double Unit, const FLinearColor& /*Nation*/, const FString& Tag, bool bUnderWay, bool bShips)
{
	TGuardValue<uint8> Painted(Finish, 128); // (ships are painted metal)
	const TArray<const TCHAR*> Show = FleetShown(Battleships, Carriers, Cruisers, Destroyers, Submarines);
	// The ships are in scale with one another: a real metre of ship is this much of the map, which makes a
	// battleship about as long as two army pieces side by side. They lie in echelon, bows to the right as the
	// eye sees them, the biggest nearest.
	const double Metre = 0.066 * Unit;
	TGuardValue<bool> Decks(bDecksPlain, DecksWanted()); // (speed: the aircraft on their decks, tc.Speed.DeckPlanes)
	const bool bTrueShips = !TrueShipsSay(Battleships, Carriers, Cruisers, Destroyers, Submarines, Tag).IsEmpty(); // (release 2, tc.Map.TrueShips)
	for (int32 K = 0; K < Show.Num(); ++K)
	{
		const FVector Where((K - (Show.Num() - 1) * 0.5) * 4.2 * Unit, (K % 2 ? 2.4 : -1.8) * Unit, 0.02 * Unit);
		const double Turn = -90.0 + (K - 1) * 4.0;
		const FString Kind(Show[K]);
		double Long = (Kind.StartsWith(TEXT("Battleship")) ? 224.0 : Kind.StartsWith(TEXT("Carrier")) ? 244.0 : Kind.StartsWith(TEXT("Cruiser")) ? 184.0 : Kind.StartsWith(TEXT("Destroyer")) ? 108.0 : 72.0) * Metre;
		double Beam = (Kind.StartsWith(TEXT("Battleship")) || Kind.StartsWith(TEXT("Carrier")) ? 30.0 : Kind.StartsWith(TEXT("Cruiser")) ? 20.0 : Kind.StartsWith(TEXT("Destroyer")) ? 11.0 : 7.0) * Metre;
		const double R = FMath::DegreesToRadians(Turn);
		// (a model's front is toward -X before it is turned: Ahead is the way her bows point on the table)
		const FVector Ahead(-FMath::Cos(R), -FMath::Sin(R), 0.0), Abeam(-Ahead.Y, Ahead.X, 0.0);
		const int32 FirstVertex = Vertices.Num(), FirstIndex = Triangles.Num(), FirstFunnel = FunnelTops.Num();
		// (Release 2, tc.Map.TrueShips.) The ship the sea battles have of her class; and her wake to the length and the beam
		// she has at the waterline.
		const FTrueShip* Sails = bTrueShips ? TrueShip(Kind.LeftChop(1), Tag) : nullptr;
		if (Sails)
		{
			Long = Sails->Long * Metre;
			Beam = Sails->Beam * Metre;
		}
		if (bShips && Sails)
		{
			TGuardValue<uint8> AsKept(Finish, 255); // (she says of each point what its paint lies on)
			Stamp(Sails->Model, Where, Metre, Turn);
		}
		else if (bShips)
		{
			Vehicle(FString(Show[K]) + Tag, Where, Metre, Turn);
		}
		if (Vertices.Num() > FirstVertex && Triangles.Num() > FirstIndex)
		{
			// (Release 2, a fleet under way: which part of the mesh is this ship, for the piece that gives her a mesh of her own.)
			FShip& Ship = Ships.AddDefaulted_GetRef();
			Ship.FirstVertex = FirstVertex;
			Ship.VertexCount = Vertices.Num() - FirstVertex;
			Ship.FirstIndex = FirstIndex;
			Ship.IndexCount = Triangles.Num() - FirstIndex;
			Ship.Middle = Where;
			Ship.Ahead = Ahead;
			// Her length and beam as her model is built (the wake's round numbers above are not her own), for how far
			// her ends and her sides move as she rides. Held near the round numbers, should a model be an odd one.
			double Foremost = 0.0, Aftmost = 0.0, Portmost = 0.0, Starmost = 0.0;
			for (int32 HullPoint = FirstVertex; HullPoint < Vertices.Num(); ++HullPoint)
			{
				const double FromMiddle = (Vertices[HullPoint].X - Where.X) * Ahead.X + (Vertices[HullPoint].Y - Where.Y) * Ahead.Y;
				const double FromKeel = (Vertices[HullPoint].X - Where.X) * Abeam.X + (Vertices[HullPoint].Y - Where.Y) * Abeam.Y;
				Foremost = FMath::Max(Foremost, FromMiddle);
				Aftmost = FMath::Min(Aftmost, FromMiddle);
				Starmost = FMath::Max(Starmost, FromKeel);
				Portmost = FMath::Min(Portmost, FromKeel);
			}
			Ship.Long = FMath::Clamp(Foremost - Aftmost, 0.6 * Long, 1.6 * Long);
			Ship.Beam = FMath::Clamp(Starmost - Portmost, 0.6 * Beam, 1.6 * Beam);
			if (Sails)
			{
				Ship.Long = Long; // (hers at the waterline: a carrier's flight deck hangs far over her sides)
				Ship.Beam = Beam;
			}
			Ship.Class = Kind.StartsWith(TEXT("Battleship")) ? 0 : Kind.StartsWith(TEXT("Carrier")) ? 1 : Kind.StartsWith(TEXT("Cruiser")) ? 2 : Kind.StartsWith(TEXT("Destroyer")) ? 3 : 4;
			// (Release 2, funnel smoke: the funnels her model brought with it are hers.)
			Ship.FirstFunnel = FirstFunnel;
			Ship.FunnelCount = FunnelTops.Num() - FirstFunnel;
		}
		if (bUnderWay)
		{
			// A ship at sea is under way. (The art director's brief of 15 November, after Brian asked for a more
			// realistic wake: a ribbon of foam astern, the V from her bow, and a curl of white at her stem, all
			// sized in her own lengths and beams. It replaces the sliver and two arms that were painted on the water.)
			const FVector Sea(Where.X, Where.Y, 0.012 * Unit);
			// How much water she has on each side before the next ship's own: half the way to her neighbour. The V
			// stops there, so that no arm crosses a neighbour's hull or her wake. (None on a side: the open sea.)
			auto Room = [&](int32 Other) -> double
			{
				if (Other < 0 || Other >= Show.Num())
				{
					return -1.0;
				}
				const FVector There((Other - (Show.Num() - 1) * 0.5) * 4.2 * Unit, (Other % 2 ? 2.4 : -1.8) * Unit, 0.0);
				return FMath::Abs(FVector::DotProduct(There - FVector(Where.X, Where.Y, 0.0), Abeam)) * 0.5;
			};
			const FVector Lower((K - 1 - (Show.Num() - 1) * 0.5) * 4.2 * Unit, 0.0, 0.0);
			const bool bLowerIsAbeam = FVector::DotProduct(Lower - FVector(Where.X, 0.0, 0.0), Abeam) > 0.0;
			const double RoomPlus = Room(bLowerIsAbeam ? K - 1 : K + 1), RoomMinus = Room(bLowerIsAbeam ? K + 1 : K - 1);
			for (int32 Passage = 0; Passage < 2; ++Passage)
			{
				LayWake(Wake[Passage], Sea, Ahead, Abeam, Long, Beam, Passage ? 1.5 : 1.0, RoomPlus, RoomMinus);
			}
		}
	}
}

int32 FMiniatureMesh::FWakeMesh::Add(const FVector& At, const FVector2D& UV, double White, double Whole, double Much, bool bBand)
{
	auto Byte = [](double Share) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Share * 255.0), 0, 255)); };
	Vertices.Add(At);
	Normals.Add(FVector::UpVector);
	UVs.Add(UV);
	Colors.Add(FColor(Byte(White), Byte(Whole), bBand ? 255 : 0, Byte(Much)));
	return Vertices.Num() - 1;
}

void FMiniatureMesh::FWakeMesh::Quad(int32 A, int32 B, int32 C, int32 D)
{
	Triangles.Append({ A, B, C, A, C, D });
}

void FMiniatureMesh::LayWake(FWakeMesh& Out, const FVector& Sea, const FVector& Ahead, const FVector& Abeam, double Long, double Beam, double Reach, double RoomPlus, double RoomMinus)
{
	ON_SCOPE_EXIT
	{
		// (every point laid here is hers: AArmyPiece::BendWake carries the foam's picture astern by her beams)
		if (bLaceWake)
		{
			Out.Beams.Reserve(Out.Vertices.Num());
			while (Out.Beams.Num() < Out.Vertices.Num())
			{
				Out.Beams.Add(static_cast<float>(Beam));
			}
		}
	};
	// 1. The stern ribbon, the main part: from the stern at the stern's own width, straight astern, a beam wide by
	// half her length and two beams at its tail, three lengths astern. It is two things laid one on the other (the
	// art director's second pass: one tone read as white paint). Under it a pale band of churned water, the sea's
	// own colour lifted and a touch greener, soft-edged, half a length longer than the foam. On it the foam: whitest
	// by the stern and whole for the first half length only, about half gone by one length and four fifths by two
	// (the material does the breaking, by how whole each point says the foam still is), its edges feathered over
	// a fifth of its width, with no hard point at its end.
	{
		const double Run = 3.0 * Long * Reach;
		auto HalfWide = [&](double Astern)
		{
			// (the stern's width at the stern, one beam by half a length, two beams at the tail)
			const double Lengths = FMath::Max(Astern, 0.0) / Long;
			return Beam * 0.5 * (Lengths < 0.5 ? FMath::Lerp(0.72, 1.0, Lengths / 0.5) : FMath::Lerp(1.0, 2.0, FMath::Min((Lengths - 0.5) / (3.0 * Reach - 0.5), 1.0)));
		};
		// The band of churned water under the foam.
		{
			const int32 Steps = 26;
			const double Reaches = Run + 0.5 * Long;
			static const double Across[5] = { -1.25, -0.7, 0.0, 0.7, 1.25 };
			int32 Before[5] = { 0, 0, 0, 0, 0 };
			for (int32 Step = 0; Step <= Steps; ++Step)
			{
				const double Far = static_cast<double>(Step) / Steps;
				const double Astern = -0.03 * Long + Far * Reaches;
				const double Wide = HalfWide(FMath::Min(Astern, Run));
				// (strongest a little astern of her, where the screws have churned it, and thinning to nothing at its end)
				const double Much = Step == Steps ? 0.0 : 0.4 * FMath::Min(1.0, Far * 10.0 + 0.5) * FMath::Pow(1.0 - Far, 0.7);
				const FVector Middle = Sea - Ahead * (Long * 0.48 + Astern);
				int32 Now[5];
				for (int32 Column = 0; Column < 5; ++Column)
				{
					const bool bEdge = Column == 0 || Column == 4;
					Now[Column] = Out.Add(Middle + Abeam * (Wide * Across[Column]), FVector2D(Astern / Beam, Wide * Across[Column] / Beam), 1.0, 1.0, bEdge ? 0.0 : Much, true);
				}
				if (Step > 0)
				{
					for (int32 Column = 0; Column < 4; ++Column)
					{
						Out.Quad(Before[Column], Before[Column + 1], Now[Column + 1], Now[Column]);
					}
				}
				FMemory::Memcpy(Before, Now, sizeof(Now));
			}
		}
		// The foam on it.
		const int32 Steps = 48;
		static const double Across[5] = { -1.0, -0.8, 0.0, 0.8, 1.0 };
		int32 Before[5] = { 0, 0, 0, 0, 0 };
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			// (the steps are short by the stern, where the foam changes fastest)
			const double Far = FMath::Pow(static_cast<double>(Step) / Steps, 1.5);
			const double Astern = -0.04 * Long + Far * Run;
			const double Lengths = FMath::Max(Astern, 0.0) / Long;
			const double Wide = HalfWide(Astern);
			const double White = 1.0 - 0.3 * Far;
			// (how whole the foam still is: whole to half a length, about half of it left at one length, a fifth at two)
			const double Whole = Lengths < 0.5 ? FMath::Lerp(1.0, 0.58, Lengths / 0.5) : Lengths < 1.0 ? FMath::Lerp(0.58, 0.43, (Lengths - 0.5) / 0.5)
				: Lengths < 2.0 ? FMath::Lerp(0.43, 0.31, Lengths - 1.0) : FMath::Lerp(0.31, 0.2, FMath::Min((Lengths - 2.0) / FMath::Max(3.0 * Reach - 2.0, 0.1), 1.0));
			const double Much = Step == Steps ? 0.0 : 1.0 - 0.55 * Far;
			const FVector Middle = Sea - Ahead * (Long * 0.48 + Astern);
			// (tc.Map.TrueShips, on torn foam: the screws' own water goes smooth and green down the middle, and the foam is left in two lanes beside it)
			const double Slick = FMath::SmoothStep(0.3, 1.2, Lengths);
			const double Heart = bLaceWake ? FMath::Lerp(1.0, 0.45, Slick) : 1.0, Lanes = bLaceWake ? FMath::Lerp(0.94, 1.2, Slick) : 0.94;
			int32 Now[5];
			for (int32 Column = 0; Column < 5; ++Column)
			{
				const bool bEdge = Column == 0 || Column == 4;
				Now[Column] = Out.Add(Middle + Abeam * (Wide * Across[Column]), FVector2D(Astern / Beam, Wide * Across[Column] / Beam),
					White, bEdge ? Whole * 0.6 : Column == 2 ? Whole * Heart : Whole * Lanes, bEdge ? 0.0 : Much);
			}
			if (Step > 0)
			{
				for (int32 Column = 0; Column < 4; ++Column)
				{
					Out.Quad(Before[Column], Before[Column + 1], Now[Column + 1], Now[Column]);
				}
			}
			FMemory::Memcpy(Before, Now, sizeof(Now));
		}
	}
	// 2. The V: two arms from her bow, about twenty degrees each side of her line, whatever her speed (speed gives
	// them only their length and their strength). Each arm is short feathered crests, faint, lying a little more
	// open than the arm itself as the crests of a ship's wave do; gone within one of her lengths astern of the
	// stern (two on passage), and sooner on a side where another ship lies.
	{
		const double Open = FMath::DegreesToRadians(20.0), Lie = FMath::DegreesToRadians(36.0);
		const FVector Bow = Sea + Ahead * (Long * 0.47);
		const double Length = (Reach > 1.0 ? 3.0 : 2.0) * (bWindSea ? 0.62 * FMath::Min(1.0, 1.2 * Reach) : 1.0) * Long / FMath::Cos(Open); // (a wind sea breaks them up sooner: drawn out to their end they were two straight beams)
		const double Strength = Reach > 1.0 ? 0.3 : 0.23;
		for (const double Side : { 1.0, -1.0 })
		{
			const double Space = Side > 0.0 ? RoomPlus : RoomMinus;
			const FVector Line = -Ahead * FMath::Cos(Open) + Abeam * (Side * FMath::Sin(Open));
			const FVector Crest = -Ahead * FMath::Cos(Lie) + Abeam * (Side * FMath::Sin(Lie));
			const FVector Thick(-Crest.Y, Crest.X, 0.0);
			int32 Nth = 0;
			for (double Out_ = Beam * 0.9; Out_ < Length; ++Nth)
			{
				// (no two crests alike: each is up to a third longer or shorter than the last, and so is the gap after it)
				const double Chance = FMath::Frac(FMath::Sin((Nth + 1) * 12.9898 + Side * 4.1414 + Long * 0.37) * 43758.5453);
				const double Chance2 = FMath::Frac(FMath::Sin((Nth + 1) * 78.233 + Side * 2.7183 + Beam * 1.93) * 24634.6345);
				ON_SCOPE_EXIT { Out_ += Beam * 1.05 * (0.7 + 0.66 * Chance2); };
				const double Share = Out_ / Length, Lateral = Out_ * FMath::Sin(Open);
				double Fade = FMath::Pow(1.0 - Share, 0.8);
				if (Space > 0.0)
				{
					if (Lateral > Space - Beam * 0.2)
					{
						break;
					}
					Fade *= FMath::Clamp((Space - Beam * 0.2 - Lateral) / (Space * 0.45), 0.0, 1.0);
				}
				const FVector At = Bow + Line * Out_;
				const double Half = Beam * (0.45 + 1.5 * Share) * (0.7 + 0.66 * Chance);
				// (on the sea of tc.Map.TrueSea, with tc.Map.ShipRide, three times as broad and broken like its own whitecaps: so thin and whole, they lay on dark water like scratches)
				const double Fat = Beam * (bWindSea ? 0.20 + 0.26 * Share : 0.09 + 0.07 * Share);
				// (a crest is brightest along its middle and fades to nothing at both ends and both sides)
				static const double Along[5] = { -1.0, -0.45, 0.0, 0.45, 1.0 };
				static const double Peak[5] = { 0.0, 0.75, 1.0, 0.75, 0.0 };
				int32 Before[3] = { 0, 0, 0 };
				for (int32 Column = 0; Column < 5; ++Column)
				{
					const FVector On = At + Crest * (Half * Along[Column]);
					int32 Now[3];
					for (int32 Row = 0; Row < 3; ++Row)
					{
						const FVector Point = On + Thick * (Fat * (Row - 1));
						Now[Row] = Out.Add(Point, FVector2D(FVector::DotProduct(Sea - Point, Ahead) / Beam, FVector::DotProduct(Point - Sea, Abeam) / Beam),
							0.92, bWindSea ? 0.22 + 0.16 * Chance2 : 1.0, Row == 1 ? (bWindSea ? 3.8 - 1.2 * Chance : 1.0) * Strength * Fade * Peak[Column] : 0.0);
					}
					if (Column > 0)
					{
						Out.Quad(Before[0], Before[1], Now[1], Now[0]);
						Out.Quad(Before[1], Before[2], Now[2], Now[1]);
					}
					FMemory::Memcpy(Before, Now, sizeof(Now));
				}
			}
		}
	}
	// 3. The bow wave: a small white curl each side of the stem, hugging the first quarter of the hull. It is
	// laid from under the hull outward, so that it meets her side whatever her lines, widens as it goes aft, and
	// peels away from her and thins out at its end.
	if (bWindSea)
	{
		// (Brian, 25 December 2026, of ships at sea: "Make the waves dynamic hitting the hull", "So it just isn't gliding".) On
		// the sea of tc.Map.TrueSea, where her ships ride (tc.Map.ShipRide), she breaks the water all along her side: thrown up and out from the stem to a third of her
		// length, then a wash of broken foam that hugs her to the stern, where the wake takes it up.
		const int32 Stations = 26;
		const double Fuller = Reach > 1.0 ? 1.0 : 0.7;
		for (const double Side : { 1.0, -1.0 })
		{
			int32 Before[4] = { 0, 0, 0, 0 };
			for (int32 Station = 0; Station <= Stations; ++Station)
			{
				const double Aft = FMath::Pow(static_cast<double>(Station) / Stations, 1.4); // 0 at the stem, 1 at the stern (the stations are close where the water changes fastest)
				const FVector On = Sea + Ahead * (Long * (0.497 - 0.977 * Aft));
				// (her side at this station: a fine entrance to the quarter length, full amidships, drawn in again to the stern the wake begins at)
				const double Hull = Beam * 0.5 * (0.82 * (1.0 - FMath::Pow(1.0 - FMath::Min(Aft / 0.25, 1.0), 1.8)) + 0.14 * FMath::SmoothStep(0.2, 0.45, Aft) - 0.24 * FMath::SmoothStep(0.7, 1.0, Aft));
				const double Thrown = Beam * Fuller * (0.1 + 0.5 * FMath::SmoothStep(0.0, 0.2, Aft)) * (1.0 - 0.72 * FMath::SmoothStep(0.22, 0.6, Aft));
				const double Left = FMath::SmoothStep(0.0, 0.02, Aft) * FMath::Lerp(1.0, 0.5, FMath::SmoothStep(0.15, 0.6, Aft)) * (0.65 + 0.35 * Fuller);
				const double Whole = FMath::Lerp(0.95, 0.6, FMath::SmoothStep(0.05, 0.45, Aft));
				const double Offsets[4] = { Hull * 0.5, Hull + Thrown * 0.35, Hull + Thrown * 0.75, Hull + Thrown };
				const double Muches[4] = { Left, Left, Left * 0.7, 0.0 };
				const double Wholes[4] = { Whole, Whole, Whole * 0.85, Whole * 0.5 };
				int32 Now[4];
				for (int32 Row = 0; Row < 4; ++Row)
				{
					const FVector Point = On + Abeam * (Side * Offsets[Row]);
					Now[Row] = Out.Add(Point, FVector2D(FVector::DotProduct(Sea - Point, Ahead) / Beam, Side * Offsets[Row] / Beam), 1.0, Wholes[Row], Muches[Row]);
				}
				if (Station > 0)
				{
					for (int32 Row = 0; Row < 3; ++Row)
					{
						Out.Quad(Before[Row], Before[Row + 1], Now[Row + 1], Now[Row]);
					}
				}
				FMemory::Memcpy(Before, Now, sizeof(Now));
			}
		}
		return;
	}
	{
		const int32 Stations = 12;
		const double Fuller = Reach > 1.0 ? 1.25 : 1.0;
		for (const double Side : { 1.0, -1.0 })
		{
			int32 Before[3] = { 0, 0, 0 };
			for (int32 Station = 0; Station <= Stations; ++Station)
			{
				const double Aft = static_cast<double>(Station) / Stations; // 0 at the stem, 1 a quarter of her length aft of it
				const FVector On = Sea + Ahead * (Long * (0.495 - 0.25 * Aft));
				// (her side at this station: a fine entrance, about four fifths of her beam by the quarter length)
				const double Hull = Beam * 0.5 * 0.82 * (1.0 - FMath::Pow(1.0 - Aft, 1.8));
				const double Thrown = Beam * Fuller * (0.1 + 0.2 * Aft) + Beam * 0.16 * Aft * Aft * Aft;
				// (it rises from nothing at the very stem, is whitest a little aft of it, and thins away by the quarter length)
				const double Left = FMath::SmoothStep(0.0, 0.12, Aft) * FMath::Pow(1.0 - Aft, 0.75);
				const double Offsets[3] = { Hull * 0.4, Hull + Thrown * 0.8, Hull + Thrown };
				const double Muches[3] = { Left, Left, 0.0 };
				int32 Now[3];
				for (int32 Row = 0; Row < 3; ++Row)
				{
					const FVector Point = On + Abeam * (Side * Offsets[Row]);
					Now[Row] = Out.Add(Point, FVector2D(FVector::DotProduct(Sea - Point, Ahead) / Beam, Side * Offsets[Row] / Beam), 1.0, Row == 2 ? 0.6 : 1.0 - 0.45 * Aft, Muches[Row]);
				}
				if (Station > 0)
				{
					Out.Quad(Before[0], Before[1], Now[1], Now[0]);
					Out.Quad(Before[1], Before[2], Now[2], Now[1]);
				}
				FMemory::Memcpy(Before, Now, sizeof(Now));
			}
		}
	}
}

void FMiniatureMesh::AirFleet(int32 Fighters, int32 Bombers, double Unit, const FLinearColor& Nation, const FString& Tag)
{
	// A patch of airfield: mown grass with a runway across it.
	Pillar(FVector(0.0, 0.0, 0.05 * Unit), 5.0 * Unit, 4.9 * Unit, 0.14 * Unit, FLinearColor(FColor::FromHex(TEXT("70804F"))), 28);
	Box(FVector(0.0, 0.0, 0.2 * Unit), FVector(1.2, 9.0, 0.03) * Unit, FLinearColor(FColor::FromHex(TEXT("8E8A80"))), 28.0);
	TGuardValue<uint8> Painted(Finish, 128); // (aircraft are painted metal)
	// The aircraft fly over it on thin stands, to the same scale as the soldiers and tanks on the army pieces
	// (a real metre is the same size on both): a bomber higher and behind, a fighter lower and to the fore.
	// A nation with no model of its own yet flies a plain machine of a likely size.
	const double Metre = 4.3 * Unit / 3.7;
	if (Bombers > 0)
	{
		const FVector At(4.0 * Unit, (Fighters > 0 ? 3.0 : 0.0) * Unit, 9.5 * Unit);
		Rod(FVector(At.X, At.Y, 0.2 * Unit), At, 0.06 * Unit, Gunmetal, 5);
		// (the table's aircraft are the plainer mesh: an airfield piece carries two, and there are dozens of airfields.
		// With the fine ones the frame took half as long again to draw.)
		if (!Vehicle(MainBomberOf(Tag), At, Metre, 68.0, false))
		{
			Aeroplane(At, 22.0 * Metre, true, Nation, Tag, 68.0);
		}
	}
	if (Fighters > 0)
	{
		const FVector At(-2.0 * Unit, (Bombers > 0 ? -3.5 : 0.0) * Unit, 4.2 * Unit);
		Rod(FVector(At.X, At.Y, 0.2 * Unit), At, 0.05 * Unit, Gunmetal, 5);
		if (!Vehicle(MainFighterOf(Tag), At, Metre, 62.0, false))
		{
			Aeroplane(At, 10.5 * Metre, false, Nation, Tag, 62.0);
		}
	}
}

// ---------------------------------------------------------------------------- scenery

void FMiniatureMesh::House(const FVector& Where, double Length, double Width, double WallHeight, double RoofHeight, const FLinearColor& WallPaint, const FLinearColor& RoofPaint, double Turn)
{
	const double Cos = FMath::Cos(FMath::DegreesToRadians(Turn)), Sin = FMath::Sin(FMath::DegreesToRadians(Turn));
	auto At = [&](double Along, double Across, double Up)
	{
		return Where + FVector(Along * Cos - Across * Sin, Along * Sin + Across * Cos, Up);
	};
	const FLinearColor Wall = Weathered(WallPaint, Where, 0u), Roof = Weathered(RoofPaint, Where, 1u); // (tc.Map.TrueTowns; or as they are)
	if (bTrim)
	{
		TrimPlots.Add(FVector(Where.X, Where.Y, 0.5 * FMath::Max(Length, Width)));
	}
	Box(Where + FVector(0.0, 0.0, WallHeight * 0.5), FVector(Length, Width, WallHeight), Wall, Turn);
	// The roof overhangs the walls a little.
	const double L = Length * 0.54, W = Width * 0.58;
	const FColor Tiles = Roof.ToFColor(true);
	const FVector RidgeA = At(-L, 0.0, WallHeight + RoofHeight), RidgeB = At(L, 0.0, WallHeight + RoofHeight);
	const FVector Along = (RidgeB - RidgeA).GetSafeNormal();
	const FVector Across = FVector(-Along.Y, Along.X, 0.0);
	Quad(At(-L, W, WallHeight), At(L, W, WallHeight), RidgeB, RidgeA, Across * RoofHeight + FVector(0.0, 0.0, W), Tiles);
	Quad(At(-L, -W, WallHeight), At(L, -W, WallHeight), RidgeB, RidgeA, -Across * RoofHeight + FVector(0.0, 0.0, W), Tiles);
	const FColor Gable = Wall.ToFColor(true);
	for (const double End : { -1.0, 1.0 })
	{
		const FVector Out = Along * End;
		const int32 A = Add(At(End * L, W, WallHeight), Out, Gable), B = Add(At(End * L, -W, WallHeight), Out, Gable), C = Add(End < 0.0 ? RidgeA : RidgeB, Out, Gable);
		Face(A, B, C, Out);
		if (bTrim)
		{
			// (the gable: an attic's worth of the house front, its window under the ridge)
			namespace Sheet = TheaterMapTowns;
			const uint32 Place = static_cast<uint32>(FMath::FloorToInt32((Where.X + Where.Y * 3.0 + End) / (0.1 * TrimUnit)));
			const double Mid = (FMath::FloorToDouble(Sheet::Throw(Place, 7u) * Sheet::Bays) + 0.5) / Sheet::Bays, Half = W / (Sheet::Spans * TrimUnit), Attic = Sheet::DownAt(Sheet::EStrip::House, 1.9 / Sheet::HouseStoreys);
			Trim[A] = FVector2D(Mid - Half, Attic);
			Trim[B] = FVector2D(Mid + Half, Attic);
			Trim[C] = FVector2D(Mid, Sheet::DownAt(Sheet::EStrip::House, 0.9 / Sheet::HouseStoreys));
		}
	}
	if (bTrimStacks && RoofHeight > 0.1 * TrimUnit && Length < 2.0 * TrimUnit)
	{
		// (its chimneys, on the ridge near one end or both)
		const uint32 Place = static_cast<uint32>(FMath::FloorToInt32((Where.X * 3.0 + Where.Y) / (0.1 * TrimUnit)));
		const ETrim Kept = TrimAs;
		TrimAs = ETrim::Stone;
		const FLinearColor Brick = Weathered(FLinearColor(FColor::FromHex(TEXT("6E4636"))), Where, 2u);
		const int32 Count = TheaterMapTowns::Throw(Place, 1u) < 0.4f ? 2 : 1;
		for (int32 K = 0; K < Count; ++K)
		{
			const double End = (K == 0) == (TheaterMapTowns::Throw(Place, 2u) < 0.5f) ? 1.0 : -1.0, High = (0.13 + 0.07 * TheaterMapTowns::Throw(Place, 3u + static_cast<uint32>(K))) * TrimUnit;
			const FVector Middle = At(End * Length * 0.36, (TheaterMapTowns::Throw(Place, 5u + static_cast<uint32>(K)) - 0.5) * 0.16 * Width, WallHeight + RoofHeight * 0.8 + High * 0.5);
			Box(Middle, FVector(0.075 * TrimUnit, 0.11 * TrimUnit, High), Brick, Turn);
		}
		TrimAs = Kept;
	}
	if (Windows)
	{
		// A window or two in each long wall, a row for each storey of a tall house.
		const int32 Storeys = FMath::Clamp(FMath::RoundToInt32(WallHeight / (Width * 0.75)), 1, 4);
		const int32 Across2 = Length > Width * 2.2 ? 3 : 2;
		for (const double Side : { -1.0, 1.0 })
		{
			for (int32 Storey = 0; Storey < Storeys; ++Storey)
			{
				for (int32 K = 0; K < Across2; ++K)
				{
					Windows->Add(At(Length * ((K + 0.5) / Across2 - 0.5) * 0.8, Side * (Width * 0.5 + Width * 0.02), WallHeight * (Storey + 0.55) / Storeys));
					Windows->Add(Across * Side);
				}
			}
		}
	}
}

void FMiniatureMesh::Fir(const FVector& Where, double Height, double Radius, const FLinearColor& Leaf)
{
	Pillar(Where + FVector(0.0, 0.0, Height * 0.12), Radius, 0.0, Height * 0.88, Leaf, 6);
}

void FMiniatureMesh::Broadleaf(const FVector& Where, double Height, double Radius, const FLinearColor& Leaf)
{
	if (bTrim && bTrimTrees)
	{
		TrimTrees.Add({ Where, Height });
		return;
	}
	const ETrim Kept = TrimAs;
	TrimAs = ETrim::Leaf;
	Ball(Where + FVector(0.0, 0.0, Height * 0.58), FVector(Radius * 2.0, Radius * 2.0, Height * 0.84), Weathered(Leaf, Where, 3u), 4, 6);
	TrimAs = Kept;
}

void FMiniatureMesh::Civic(const FVector& Where, double Unit, int32 Line, int32 Level, bool bGoing, const FLinearColor& Nation)
{
	const double S = Unit;
	auto P = [&Where, S](double North, double East, double Up) { return Where + FVector(North, East, Up) * S; };
	// (release 2, tc.Map.TrueTowns: Left is how much of its light a paint keeps under the town's soot; all of it with the switch off)
	auto Hex = [this](const TCHAR* Code, float Left = 1.0f) { return Left < 1.0f ? Sooted(FLinearColor(FColor::FromHex(Code)), Left) : FLinearColor(FColor::FromHex(Code)); };
	const FLinearColor Cream = Hex(TEXT("E6DCC4"), 0.75f), Ashlar = Hex(TEXT("D9D2C0"), 0.7f), White = Hex(TEXT("EFEBE0"), 0.7f), Brick = Hex(TEXT("8E5644")), Tile = Hex(TEXT("A04A31"));
	const FLinearColor Slate = Hex(TEXT("555A60")), Wood = Hex(TEXT("8A6A45"), 0.8f), Cobble = Hex(TEXT("8F887A")), Copper = Hex(TEXT("6FA08C"), 0.55f), Gilt = Hex(TEXT("C9A227"), 0.7f);
	const FLinearColor Tenting = Hex(TEXT("C9BE9A"), 0.7f), Wheat = Hex(TEXT("D2B052"), 0.6f), Crop = Hex(TEXT("7C9A52"), 0.6f), Straw = Hex(TEXT("D8C277"), 0.65f), Tin = Hex(TEXT("A9ADB0"), 0.65f);
	const FLinearColor Red = Hex(TEXT("BE2A26")), Drill = Hex(TEXT("C9B487"), 0.6f), Hut = Hex(TEXT("6B7355")), Lawn = Hex(TEXT("6E8B4C"), 0.6f), Leaf = Hex(TEXT("4F6B3A"));
	// (and what a thing wears from the towns' sheet, where its shape does not say it: plain stuff for canvas, trodden earth and scaffolding)
	bTrimStacks = bTrim;
	TrimAs = ETrim::Own;
	ON_SCOPE_EXIT { bTrimStacks = false; TrimAs = ETrim::Own; };
	auto Laid = [this](const FVector& Middle, const FVector& Size, const FLinearColor& Paint, ETrim As)
	{
		TrimAs = As;
		Box(Middle, Size, Paint);
		TrimAs = ETrim::Own;
	};
	TArray<FVector>* const Lit = Windows; // (the scaffolding and the small things have no windows to light)

	// Builders at work: a half-built wall inside a cage of poles, with a derrick over it.
	auto Scaffold = [&](double North, double East)
	{
		Windows = nullptr;
		Laid(P(North, East, 0.17), FVector(0.5, 0.5, 0.34) * S, Brick, ETrim::Stone);
		for (const double A : { -1.0, 1.0 })
		{
			for (const double B : { -1.0, 1.0 })
			{
				Rod(P(North + A * 0.32, East + B * 0.32, 0.0), P(North + A * 0.32, East + B * 0.32, 0.8), 0.018 * S, Wood, 4);
			}
			for (const double High : { 0.3, 0.62 })
			{
				Rod(P(North + A * 0.32, East - 0.32, High), P(North + A * 0.32, East + 0.32, High), 0.014 * S, Wood, 4);
				Rod(P(North - 0.32, East + A * 0.32, High), P(North + 0.32, East + A * 0.32, High), 0.014 * S, Wood, 4);
			}
		}
		Rod(P(North + 0.32, East + 0.32, 0.8), P(North - 0.1, East - 0.1, 1.05), 0.016 * S, Wood, 4);
		Rod(P(North - 0.1, East - 0.1, 1.05), P(North - 0.1, East - 0.1, 0.55), 0.006 * S, Slate, 4);
		Windows = Lit;
	};
	// A flag on a pole, in the holder's colour.
	auto Flag = [&](double North, double East, double High)
	{
		Rod(P(North, East, 0.0), P(North, East, High), 0.016 * S, Ashlar, 5);
		Laid(P(North, East + 0.17, High - 0.1), FVector(0.02, 0.34, 0.2) * S, Nation, ETrim::Stone);
	};
	if (Level <= 0)
	{
		Laid(P(0.0, 0.0, 0.015), FVector(1.1, 1.1, 0.03) * S, Cobble, ETrim::Paving);
		Scaffold(0.0, 0.0);
		return;
	}
	switch (Line)
	{
	case 0: // commerce: a market hall with its stalls, then a bank, then a domed exchange
	{
		Laid(P(0.0, 0.0, 0.015), FVector(1.9, 2.4, 0.03) * S, Cobble, ETrim::Paving);
		House(P(0.3, 0.0, 0.0), 1.5 * S, 0.66 * S, 0.4 * S, 0.34 * S, Cream, Tile, 90.0);
		Windows = nullptr;
		TrimAs = ETrim::Stone; // (canvas and planks)
		static const TCHAR* Awnings[] = { TEXT("B8342B"), TEXT("ECE3CC"), TEXT("2F6C96"), TEXT("D39B3A") };
		for (int32 Stall = 0; Stall < 4; ++Stall)
		{
			const double East = (Stall - 1.5) * 0.42;
			Box(P(-0.5, East, 0.07), FVector(0.2, 0.24, 0.14) * S, Wood);
			Box(P(-0.5, East, 0.2), FVector(0.3, 0.32, 0.03) * S, Hex(Awnings[Stall], 0.75f), 0.0, 12.0);
		}
		TrimAs = ETrim::Own;
		Windows = Lit;
		if (Level >= 2)
		{
			Box(P(0.25, -1.45, 0.48), FVector(0.72, 0.6, 0.96) * S, Ashlar);
			Box(P(0.25, -1.45, 0.99), FVector(0.8, 0.68, 0.06) * S, Slate);
			for (int32 Column = 0; Column < 4; ++Column)
			{
				Pillar(P(-0.16, -1.45 + (Column - 1.5) * 0.16, 0.0), 0.035 * S, 0.03 * S, 0.8 * S, White, 6);
			}
		}
		if (Level >= 3)
		{
			Pillar(P(0.25, 1.5, 0.0), 0.44 * S, 0.44 * S, 0.62 * S, Ashlar, 12);
			Ball(P(0.25, 1.5, 0.74), FVector(0.86, 0.86, 0.62) * S, Copper, 5, 10);
			Pillar(P(0.25, 1.5, 1.0), 0.04 * S, 0.0, 0.34 * S, Gilt, 6);
		}
		if (bGoing) { Scaffold(-0.45, Level >= 2 ? 1.5 : -1.45); }
		break;
	}
	case 1: // farming: a barn among striped fields, then silos, then a canning works
	{
		Windows = nullptr;
		for (int32 Strip = 0; Strip < 6; ++Strip)
		{
			Laid(P((Strip - 2.5) * 0.34, 0.95, 0.012), FVector(0.3, 1.5, 0.024) * S, Strip % 2 == 0 ? Wheat : Crop, ETrim::Garden);
		}
		House(P(0.1, -0.5, 0.0), 1.0 * S, 0.58 * S, 0.36 * S, 0.38 * S, Hex(TEXT("8C3B2E")), Hex(TEXT("4B4038")), 0.0);
		Ball(P(-0.75, -0.2, 0.1), FVector(0.3, 0.3, 0.24) * S, Straw, 4, 8);
		Ball(P(-0.75, -0.62, 0.1), FVector(0.3, 0.3, 0.24) * S, Straw, 4, 8);
		if (Level >= 2)
		{
			for (const double East : { -1.25, -1.72 })
			{
				Pillar(P(0.35, East, 0.0), 0.2 * S, 0.2 * S, 0.8 * S, Tin, 10);
				Pillar(P(0.35, East, 0.8), 0.22 * S, 0.0, 0.2 * S, Slate, 10);
			}
		}
		if (Level >= 3)
		{
			Windows = Lit;
			House(P(1.05, -0.7, 0.0), 1.5 * S, 0.6 * S, 0.44 * S, 0.18 * S, Brick, Slate, 90.0);
			Windows = nullptr;
			Pillar(P(1.05, 0.25, 0.0), 0.09 * S, 0.065 * S, 1.25 * S, Brick, 8);
		}
		Windows = Lit;
		if (bGoing) { Scaffold(-0.6, -1.4); }
		break;
	}
	case 2: // learning: a schoolhouse with a bell tower, then wings, then an observatory and a mast
	{
		Laid(P(0.0, 0.0, 0.012), FVector(1.9, 2.3, 0.024) * S, Lawn, ETrim::Garden);
		House(P(0.2, 0.0, 0.0), 1.25 * S, 0.6 * S, 0.5 * S, 0.32 * S, Brick, Slate, 90.0);
		Box(P(0.2, 0.0, 0.55), FVector(0.3, 0.3, 1.1) * S, Brick);
		Pillar(P(0.2, 0.0, 1.1), 0.24 * S, 0.0, 0.36 * S, Slate, 4);
		if (Level >= 2)
		{
			for (const double Side : { -1.0, 1.0 })
			{
				House(P(-0.25, Side * 0.86, 0.0), 0.95 * S, 0.5 * S, 0.5 * S, 0.28 * S, Brick, Slate, 0.0);
			}
		}
		if (Level >= 3)
		{
			Pillar(P(0.75, -1.25, 0.0), 0.3 * S, 0.3 * S, 0.5 * S, White, 10);
			Ball(P(0.75, -1.25, 0.6), FVector(0.6, 0.6, 0.5) * S, White, 5, 10);
			Windows = nullptr;
			Rod(P(0.75, 1.3, 0.0), P(0.75, 1.3, 1.7), 0.02 * S, Slate, 4);
			for (const double High : { 0.6, 1.1, 1.5 })
			{
				Rod(P(0.75, 1.3 - 0.16, High), P(0.75, 1.3 + 0.16, High), 0.012 * S, Slate, 4);
			}
			Windows = Lit;
		}
		if (bGoing) { Scaffold(-0.95, 0.0); }
		break;
	}
	case 3: // training: a drill ground with tents and a flag, then barrack huts, then an officers' school
	{
		Windows = nullptr;
		Laid(P(0.0, 0.0, 0.012), FVector(2.0, 2.3, 0.024) * S, Drill, ETrim::Garden);
		Flag(0.75, 0.0, 1.25);
		if (Level == 1)
		{
			TrimAs = ETrim::Stone;
			bTrimStacks = false;
			for (int32 Tent = 0; Tent < 4; ++Tent)
			{
				House(P(-0.55, (Tent - 1.5) * 0.48, 0.0), 0.5 * S, 0.34 * S, 0.04 * S, 0.24 * S, Tenting, Tenting, 0.0);
			}
			TrimAs = ETrim::Own;
			bTrimStacks = bTrim;
		}
		Windows = Lit;
		if (Level >= 2)
		{
			for (int32 Row = 0; Row < 3; ++Row)
			{
				House(P(-0.72 + Row * 0.42, -0.25, 0.0), 1.5 * S, 0.32 * S, 0.24 * S, 0.14 * S, Hut, Hex(TEXT("3F4338")), 90.0);
			}
		}
		if (Level >= 3)
		{
			House(P(0.1, 0.85, 0.0), 1.1 * S, 0.56 * S, 0.56 * S, 0.28 * S, Ashlar, Slate, 0.0);
			Box(P(0.55, 0.85, 0.5), FVector(0.3, 0.3, 1.0) * S, Ashlar);
			Pillar(P(0.55, 0.85, 1.0), 0.22 * S, 0.0, 0.3 * S, Slate, 4);
		}
		if (bGoing) { Scaffold(-0.7, 0.95); }
		break;
	}
	case 4: // medicine: an aid post under canvas, then a hospital with two wings, then a rest home in a garden
	{
		// A red cross laid out on the ground, as on the roof of every hospital, where it can be read from above.
		Windows = nullptr;
		TrimAs = ETrim::Stone;
		Box(P(-0.75, 0.0, 0.02), FVector(0.66, 0.66, 0.04) * S, White);
		Box(P(-0.75, 0.0, 0.045), FVector(0.5, 0.15, 0.02) * S, Red);
		Box(P(-0.75, 0.0, 0.045), FVector(0.15, 0.5, 0.02) * S, Red);
		if (Level == 1)
		{
			bTrimStacks = false; // (canvas)
			House(P(0.15, 0.0, 0.0), 1.0 * S, 0.62 * S, 0.12 * S, 0.4 * S, White, Tenting, 90.0);
			House(P(0.15, 0.85, 0.0), 0.5 * S, 0.36 * S, 0.05 * S, 0.26 * S, Tenting, Tenting, 90.0);
			bTrimStacks = bTrim;
		}
		TrimAs = ETrim::Own;
		Windows = Lit;
		if (Level >= 2)
		{
			Box(P(0.25, 0.0, 0.4), FVector(0.6, 1.7, 0.8) * S, White);
			Box(P(0.25, 0.0, 0.83), FVector(0.68, 1.78, 0.06) * S, Slate);
			for (const double Side : { -1.0, 1.0 })
			{
				Box(P(-0.05, Side * 0.7, 0.3), FVector(0.9, 0.42, 0.6) * S, White);
				Box(P(-0.05, Side * 0.7, 0.63), FVector(0.98, 0.5, 0.06) * S, Slate);
			}
			if (Lit)
			{
				for (int32 K = 0; K < 5; ++K)
				{
					Lit->Add(P(-0.06, (K - 2) * 0.3, 0.5));
					Lit->Add(FVector(-1.0, 0.0, 0.0));
				}
			}
		}
		if (Level >= 3)
		{
			House(P(0.2, 1.55, 0.0), 0.8 * S, 0.56 * S, 0.42 * S, 0.3 * S, Cream, Tile, 0.0);
			Windows = nullptr;
			Laid(P(-0.55, 1.5, 0.012), FVector(0.7, 0.9, 0.024) * S, Lawn, ETrim::Garden);
			Broadleaf(P(-0.5, 1.25, 0.0), 0.5 * S, 0.2 * S, Leaf);
			Broadleaf(P(-0.62, 1.75, 0.0), 0.44 * S, 0.18 * S, Leaf);
			Windows = Lit;
		}
		if (bGoing) { Scaffold(0.9, -1.2); }
		break;
	}
	default: // administration: a town hall with a clock tower, then a colonnade and a wing, then the governor's block
	{
		Laid(P(0.0, 0.0, 0.015), FVector(1.9, 2.2, 0.03) * S, Cobble, ETrim::Paving);
		House(P(0.25, 0.0, 0.0), 1.3 * S, 0.7 * S, 0.55 * S, 0.36 * S, Cream, Tile, 90.0);
		Box(P(0.25, 0.0, 0.75), FVector(0.34, 0.34, 1.5) * S, Cream);
		Laid(P(0.07, 0.0, 1.2), FVector(0.02, 0.2, 0.2) * S, White, ETrim::Stone); // the clock
		Pillar(P(0.25, 0.0, 1.5), 0.27 * S, 0.0, 0.46 * S, Copper, 4);
		Windows = nullptr;
		Flag(-0.7, 0.0, Level >= 3 ? 1.5 : 1.1);
		if (Level >= 2)
		{
			for (int32 Column = 0; Column < 6; ++Column)
			{
				Pillar(P(-0.2, (Column - 2.5) * 0.22, 0.0), 0.035 * S, 0.03 * S, 0.5 * S, White, 6);
			}
			Box(P(-0.2, 0.0, 0.53), FVector(0.16, 1.3, 0.06) * S, Ashlar);
			Windows = Lit;
			House(P(0.25, 1.05, 0.0), 0.8 * S, 0.6 * S, 0.5 * S, 0.3 * S, Cream, Tile, 0.0);
		}
		if (Level >= 3)
		{
			Windows = Lit;
			Box(P(0.85, -0.2, 0.5), FVector(0.5, 1.9, 1.0) * S, Ashlar);
			Box(P(0.85, -0.2, 1.03), FVector(0.58, 1.98, 0.06) * S, Slate);
			House(P(0.25, -1.05, 0.0), 0.8 * S, 0.6 * S, 0.5 * S, 0.3 * S, Cream, Tile, 0.0);
		}
		Windows = Lit;
		if (bGoing) { Scaffold(-0.75, -0.95); }
		break;
	}
	}
	Windows = Lit;
}

void FMiniatureMesh::Town(const FVector& Where, double Unit, int32 Houses, bool bCapital, bool bCity, int32 Works, int32 Seed, TArray<FVector>* OutChimneys, bool bHarbour)
{
	FRandomStream Random(Seed * 7919 + 13);
	static const TCHAR* WallPaints[] = { TEXT("E6DCC4"), TEXT("D8C8A6"), TEXT("CEC6B6"), TEXT("E2D2AE"), TEXT("C9B79A") };
	static const TCHAR* RoofPaints[] = { TEXT("9A4A32"), TEXT("7C3F2E"), TEXT("5E5A58"), TEXT("8B5A3C"), TEXT("A65B3A") };
	const FLinearColor StoneWork(FColor::FromHex(TEXT("D9D2C0")));
	const FLinearColor Copper(FColor::FromHex(TEXT("6FA08C")));
	const FLinearColor Brick(FColor::FromHex(TEXT("7A5547")));
	const FLinearColor Soot(FColor::FromHex(TEXT("3B3532")));
	const FLinearColor Slate(FColor::FromHex(TEXT("5E5A58")));
	const FLinearColor Cobble(FColor::FromHex(TEXT("8F887A")));
	const FLinearColor Gilt(FColor::FromHex(TEXT("C9A227")));
	const FLinearColor Leaf(FColor::FromHex(TEXT("4F6B3A"))), LeafLight(FColor::FromHex(TEXT("668249")));
	auto Out = [&Where](double Angle, double Distance) { return Where + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Distance; };

	// The great building in the middle: a domed palace for a capital, a church with a tower for a city.
	double Clear = 0.0;
	const bool bTown = !bCapital && !bCity;
	if (bCapital)
	{
		// The palace: a long front with a wing at each end, a row of columns before it, a flight of steps, and the dome.
		Box(Where + FVector(0.0, 0.0, 0.04 * Unit), FVector(2.9, 3.6, 0.08) * Unit, Cobble); // the square it stands in
		Box(Where + FVector(0.0, 0.0, 0.45 * Unit), FVector(1.5, 2.3, 0.9) * Unit, StoneWork);
		for (const double Wing : { -1.0, 1.0 })
		{
			Box(Where + FVector(0.25 * Unit, Wing * 1.35 * Unit, 0.38 * Unit), FVector(1.9, 0.55, 0.76) * Unit, StoneWork);
			Box(Where + FVector(0.25 * Unit, Wing * 1.35 * Unit, 0.79 * Unit), FVector(2.0, 0.65, 0.06) * Unit, Slate);
		}
		for (int32 Column = 0; Column < 6; ++Column)
		{
			Pillar(Where + FVector(0.86 * Unit, (Column - 2.5) * 0.36 * Unit, 0.08 * Unit), 0.06 * Unit, 0.05 * Unit, 0.72 * Unit, StoneWork, 6);
		}
		Box(Where + FVector(0.86 * Unit, 0.0, 0.84 * Unit), FVector(0.24, 2.1, 0.1) * Unit, StoneWork); // the entablature they carry
		for (int32 Step = 0; Step < 3; ++Step)
		{
			Box(Where + FVector((1.05 + Step * 0.09) * Unit, 0.0, (0.15 - Step * 0.04) * Unit), FVector(0.1, 1.9, 0.06) * Unit, Cobble);
		}
		Box(Where + FVector(0.0, 0.0, 0.93 * Unit), FVector(1.6, 2.4, 0.06) * Unit, Slate);
		Pillar(Where + FVector(0.0, 0.0, 0.9 * Unit), 0.5 * Unit, 0.5 * Unit, 0.35 * Unit, StoneWork, 12);
		Ball(Where + FVector(0.0, 0.0, 1.25 * Unit), FVector(1.0, 1.0, 0.9) * Unit, Copper, 5, 10);
		Pillar(Where + FVector(0.0, 0.0, 1.65 * Unit), 0.06 * Unit, 0.0, 0.5 * Unit, Gilt, 6);
		if (Windows)
		{
			for (int32 K = 0; K < 7; ++K)
			{
				for (const double Side : { -1.0, 1.0 })
				{
					Windows->Add(Where + FVector(Side * 0.76 * Unit, (K - 3) * 0.3 * Unit, 0.52 * Unit));
					Windows->Add(FVector(Side, 0.0, 0.0));
				}
			}
		}
		Clear = 2.1 * Unit;
	}
	else if (bCity)
	{
		// The church with its tower, the town hall across the square from it, and the railway station on the edge.
		Box(Where + FVector(0.0, 0.0, 0.03 * Unit), FVector(2.2, 2.6, 0.06) * Unit, Cobble);
		House(Where + FVector(0.0, -0.5 * Unit, 0.0), 1.5 * Unit, 0.7 * Unit, 0.6 * Unit, 0.45 * Unit, StoneWork, Slate, 0.0);
		Box(Where + FVector(0.0, 0.45 * Unit, 0.7 * Unit), FVector(0.5, 0.5, 1.4) * Unit, StoneWork);
		Pillar(Where + FVector(0.0, 0.45 * Unit, 1.4 * Unit), 0.36 * Unit, 0.0, 0.8 * Unit, Slate, 4);
		Pillar(Where + FVector(0.0, 0.45 * Unit, 2.2 * Unit), 0.03 * Unit, 0.0, 0.25 * Unit, Gilt, 4);
		House(Where + FVector(-0.75 * Unit, 0.2 * Unit, 0.0), 1.0 * Unit, 0.6 * Unit, 0.62 * Unit, 0.25 * Unit, FLinearColor(FColor::FromHex(TEXT("C9B79A"))), FLinearColor(FColor::FromHex(TEXT("7C3F2E"))), 90.0);
		Box(Where + FVector(-0.75 * Unit, 0.2 * Unit, 0.95 * Unit), FVector(0.22, 0.22, 0.4) * Unit, FLinearColor(FColor::FromHex(TEXT("C9B79A"))));
		Pillar(Where + FVector(-0.75 * Unit, 0.2 * Unit, 1.15 * Unit), 0.17 * Unit, 0.0, 0.3 * Unit, Copper, 4);
		Clear = 1.5 * Unit;
	}
	else if (Houses >= 6)
	{
		// A town of some size has its church: a nave and a steeple.
		House(Where, 0.9 * Unit, 0.45 * Unit, 0.42 * Unit, 0.3 * Unit, StoneWork, Slate, 20.0);
		Box(Where + FVector(0.5 * Unit, 0.18 * Unit, 0.45 * Unit), FVector(0.3, 0.3, 0.9) * Unit, StoneWork, 20.0);
		Pillar(Where + FVector(0.5 * Unit, 0.18 * Unit, 0.9 * Unit), 0.22 * Unit, 0.0, 0.6 * Unit, Slate, 4);
		Clear = 0.75 * Unit;
	}

	// Houses round it, closer packed toward the middle, each turned its own way. In a city and a capital the
	// inner ones are tall tenements with flat-pitched roofs.
	const double Spread = (0.9 + 0.36 * FMath::Sqrt(static_cast<double>(Houses))) * Unit;
	const int32 Tall = bCapital ? 6 : bCity ? 4 : 0;
	const int32 All = Houses + Tall;
	for (int32 K = 0; K < All; ++K)
	{
		const double Angle = K * 2.39996 + Random.FRandRange(-0.3f, 0.3f); // the golden angle scatters them evenly
		const double Distance = Clear + Spread * FMath::Sqrt((K + 0.6) / All);
		const FVector At = Out(Angle, Distance);
		const FLinearColor Wall(FColor::FromHex(WallPaints[Random.RandRange(0, 4)])), Roof(FColor::FromHex(RoofPaints[Random.RandRange(0, 4)]));
		if (K < Tall)
		{
			// A block of flats: three or four storeys round a stair, facing the square.
			House(At, Random.FRandRange(0.8f, 1.1f) * Unit, Random.FRandRange(0.5f, 0.62f) * Unit, Random.FRandRange(0.75f, 1.05f) * Unit, 0.16 * Unit, Wall, Slate, FMath::RadiansToDegrees(Angle) + 90.0);
			continue;
		}
		const double Length = Random.FRandRange(0.62f, 0.95f) * Unit, Width = Random.FRandRange(0.42f, 0.58f) * Unit;
		const double Turn = Random.FRandRange(0.0f, 180.0f);
		House(At, Length, Width, Random.FRandRange(0.3f, 0.5f) * Unit, Random.FRandRange(0.22f, 0.34f) * Unit, Wall, Roof, Turn);
		// A chimney on the ridge of some, and a tree in the garden of others.
		if (K % 3 == 0)
		{
			Box(At + FVector(0.0, 0.0, 0.62 * Unit), FVector(0.09, 0.09, 0.3) * Unit, Brick, Turn);
		}
		if (K % 2 == 1)
		{
			const FVector Garden = Out(Angle + 0.5, Distance + 0.55 * Unit);
			Broadleaf(Garden, Random.FRandRange(0.45f, 0.7f) * Unit, Random.FRandRange(0.16f, 0.24f) * Unit, K % 4 == 1 ? Leaf : LeafLight);
		}
	}

	// The roads through it: two that cross in the middle, laid on the ground under everything.
	const double Reach = Clear + Spread + 0.5 * Unit;
	const double Lane = Random.FRandRange(0.0f, 60.0f);
	Box(Where + FVector(0.0, 0.0, 0.012 * Unit), FVector(Reach * 2.0, 0.2 * Unit, 0.024 * Unit), Cobble, Lane);
	Box(Where + FVector(0.0, 0.0, 0.014 * Unit), FVector(Reach * 1.7, 0.18 * Unit, 0.028 * Unit), Cobble, Lane + 78.0);

	// A city's railway station, out along one of the roads: a long hall with a glazed roof and a clock turret.
	if (bCity || bCapital)
	{
		const double Angle = FMath::DegreesToRadians(Lane) + PI;
		const FVector At = Out(Angle, Reach + 0.2 * Unit);
		const double Turn = Lane + 90.0;
		House(At, 1.7 * Unit, 0.6 * Unit, 0.4 * Unit, 0.2 * Unit, FLinearColor(FColor::FromHex(TEXT("B9A27E"))), FLinearColor(FColor::FromHex(TEXT("6E7C80"))), Turn);
		Box(At + FVector(0.0, 0.0, 0.62 * Unit), FVector(0.24, 0.24, 0.44) * Unit, FLinearColor(FColor::FromHex(TEXT("B9A27E"))), Turn);
		Pillar(At + FVector(0.0, 0.0, 0.84 * Unit), 0.19 * Unit, 0.0, 0.22 * Unit, Slate, 4);
	}

	// A harbour town has a quay with a crane and a warehouse or two, on the side the works are not.
	if (bHarbour)
	{
		const double Angle = 0.9 + PI;
		const FVector At = Out(Angle, Reach + 0.3 * Unit);
		const double Turn = FMath::RadiansToDegrees(Angle) + 90.0;
		Box(At + FVector(0.0, 0.0, 0.05 * Unit), FVector(2.2, 0.7, 0.1) * Unit, Cobble, Turn);
		House(At + FVector(0.0, 0.0, 0.1 * Unit), 0.9 * Unit, 0.45 * Unit, 0.3 * Unit, 0.14 * Unit, Brick, Soot, Turn);
		const FVector Crane = Out(Angle + 0.32, Reach + 0.3 * Unit) + FVector(0.0, 0.0, 0.1 * Unit);
		Pillar(Crane, 0.1 * Unit, 0.06 * Unit, 0.9 * Unit, Soot, 4);
		Rod(Crane + FVector(0.0, 0.0, 0.85 * Unit), Crane + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * 0.7 * Unit + FVector(0.0, 0.0, 1.15 * Unit), 0.035 * Unit, Soot, 4);
	}

	// The works, out at the edge: a long shed with a chimney.
	for (int32 K = 0; K < Works; ++K)
	{
		const double Angle = 0.9 + K * 2.1;
		const FVector At = Out(Angle, Reach + 0.5 * Unit);
		const double Turn = FMath::RadiansToDegrees(Angle) + 90.0;
		House(At, 1.5 * Unit, 0.8 * Unit, 0.5 * Unit, 0.22 * Unit, Brick, Soot, Turn);
		// A saw-toothed north-light roof on a second shed beside it.
		const FVector Beside = At + FVector(-FMath::Sin(Angle), FMath::Cos(Angle), 0.0) * 0.95 * Unit;
		Box(Beside + FVector(0.0, 0.0, 0.2 * Unit), FVector(1.2, 0.7, 0.4) * Unit, Brick, Turn);
		for (int32 Tooth = 0; Tooth < 3; ++Tooth)
		{
			Box(Beside + FVector(FMath::Cos(FMath::DegreesToRadians(Turn)), FMath::Sin(FMath::DegreesToRadians(Turn)), 0.0) * ((Tooth - 1) * 0.4 * Unit) + FVector(0.0, 0.0, 0.46 * Unit), FVector(0.3, 0.7, 0.1) * Unit, Soot, Turn, 22.0);
		}
		Pillar(At + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * 0.6 * Unit, 0.13 * Unit, 0.09 * Unit, 1.5 * Unit, Brick, 7);
		if (OutChimneys)
		{
			OutChimneys->Add(At + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * 0.6 * Unit + FVector(0.0, 0.0, 1.5 * Unit));
		}
	}
	(void)bTown;
}

void FMiniatureMesh::Township(const FTownSite& Site, TArray<FVector>* OutChimneys, TArray<FVector2D>* OutQuarters, FVector* OutBeacon, FVector* OutLandmarkTop, TArray<FVector2D>* OutAvenues)
{
	FRandomStream Dice(Site.Seed * 7919 + 13);
	const double U = Site.Unit * (Site.bPacked ? 0.85 : 1.0); // a house is under one of these long (a little smaller where the town is packed into a small province)
	const double PerMap = Site.MapUnit, Reach = Site.Radius; // (the plan is laid out in map units, and built in the table's)
	const double Um = U / PerMap; // one house-unit, in map units
	// (release 2, tc.Map.TrueTowns: the paint below is what a thing is made of; what it wears from the towns' sheet is said
	// by TrimAs where its shape does not say it, and its chimneys are not seen from high up)
	TrimUnit = U;
	TrimAs = ETrim::Own;
	// (chimneys where houses have hearths: middle, western, southern and northern Europe, the New World and Siberia)
	const bool bStacks = bTrim && !Site.bFar && (Site.Look <= 3 || Site.Look == 5 || Site.Look == 6 || Site.Look == 11);
	bTrimStacks = bStacks;

	// ---- The paint of the place: walls and roofs by its part of Europe.
	static const TCHAR* WallsOf[12][5] = {
		{ TEXT("E6DCC4"), TEXT("D8C8A6"), TEXT("CEC6B6"), TEXT("E2D2AE"), TEXT("C9B79A") }, // middle Europe: plaster
		{ TEXT("8E5A48"), TEXT("A0705A"), TEXT("C9B79A"), TEXT("B8A890"), TEXT("7A5547") }, // the north-west: brick
		{ TEXT("F0E8D8"), TEXT("E8DCC0"), TEXT("F2E4C8"), TEXT("E0D0B0"), TEXT("EDE0CC") }, // the south: whitewash
		{ TEXT("7A3B2E"), TEXT("8A5A3C"), TEXT("6B5236"), TEXT("C9B79A"), TEXT("9A6A4A") }, // the north and east: painted timber
		{ TEXT("EDE3CF"), TEXT("E6D8BC"), TEXT("F3EAD6"), TEXT("DCCFB4"), TEXT("E9DEC8") }, // the far south: pale plaster
		// (The art director's round 30. A town takes the kit of the land it stands in: Europe's rule by latitude gave
		// Washington the orange roofs of the Mediterranean and Mexico City the white roofs of North Africa.)
		{ TEXT("925846"), TEXT("C8BCA2"), TEXT("925846"), TEXT("C8BCA2"), TEXT("8C5443") }, // north of Mexico: brick 146,88,70 and cream 200,188,162, about half and half
		{ TEXT("E4DCC8"), TEXT("E4DCC8"), TEXT("CEA464"), TEXT("E6DECA"), TEXT("CEA464") }, // the plaza town: white 228,220,200, ochre 206,164,100 on about a third
		// (Release 2, the far side: the art director's world brief, section 3.4. A town takes the kit of the land it
		// stands in, whoever holds it; see ACampaignMapActor's sites for where each goes.)
		{ TEXT("86827A"), TEXT("7E7A72"), TEXT("8E8A80"), TEXT("908A7E"), TEXT("7A7872") }, // the walled town (China, Korea, Manchuria, Formosa): grey brick 134,130,122
		{ TEXT("625040"), TEXT("E0DACC"), TEXT("5A4A3C"), TEXT("DCD4C4"), TEXT("6A5644") }, // the timber town (Japan): dark timber 98,80,64 and white plaster 224,218,204
		{ TEXT("B69C70"), TEXT("AE946A"), TEXT("BEA478"), TEXT("B49A6E"), TEXT("A88E64") }, // thatch and tin (the Indies, Siam, Indochina, Malaya, the Philippines, the islands, Africa's middle): cane 182,156,112
		{ TEXT("E4DCCA"), TEXT("CEB488"), TEXT("B26A50"), TEXT("E0D6C2"), TEXT("C8AE84") }, // the Indian town (India, Ceylon, Burma): whitewash 228,220,202, buff 206,180,136, red stone 178,106,80
		{ TEXT("7C6046"), TEXT("74583E"), TEXT("84684C"), TEXT("6E5440"), TEXT("7C6046") }, // the railway town (Siberia, the Soviet Far East): log 124,96,70
	};
	static const TCHAR* RoofsOf[12][5] = {
		{ TEXT("9A4A32"), TEXT("7C3F2E"), TEXT("5E5A58"), TEXT("8B5A3C"), TEXT("A65B3A") }, // red tile, some slate
		{ TEXT("4E5560"), TEXT("5E5A58"), TEXT("444B55"), TEXT("6A6660"), TEXT("3F454D") }, // slate
		{ TEXT("C2643A"), TEXT("B4552F"), TEXT("CC7040"), TEXT("A84E30"), TEXT("BD6A45") }, // terracotta
		{ TEXT("3E4640"), TEXT("4A4440"), TEXT("55504A"), TEXT("2F3A36"), TEXT("5A5248") }, // dark shingle and tin
		{ TEXT("D9CDB4"), TEXT("CFC2A6"), TEXT("E0D5BE"), TEXT("C6B99C"), TEXT("D3C7AE") }, // flat roofs, the colour of their walls
		{ TEXT("484644"), TEXT("444240"), TEXT("4C4A48"), TEXT("484644"), TEXT("464442") }, // tar 72,70,68 (on pitched roofs, until there are flat ones)
		{ TEXT("AC5E40"), TEXT("A85A3C"), TEXT("B06244"), TEXT("AC5E40"), TEXT("A65A3E") }, // low red tile 172,94,64
		{ TEXT("5C646C"), TEXT("545C64"), TEXT("646A70"), TEXT("5A6068"), TEXT("4E565E") }, // grey-blue tile 92,100,108
		{ TEXT("4A525E"), TEXT("464E5A"), TEXT("4E5662"), TEXT("4A525E"), TEXT("424A56") }, // blue-grey tile 74,82,94
		{ TEXT("9C8256"), TEXT("927A50"), TEXT("A48A5E"), TEXT("9CA2A4"), TEXT("968058") }, // thatch 156,130,86, one in five tin 156,162,164
		{ TEXT("D6CCB6"), TEXT("C2A87E"), TEXT("BCA282"), TEXT("D2C6AE"), TEXT("A8644C") }, // flat roofs, near the colour of their walls
		{ TEXT("607A60"), TEXT("964E3E"), TEXT("5A725A"), TEXT("8E4A3A"), TEXT("667E64") }, // green 96,122,96 and iron red 150,78,62
	};
	const int32 Look = FMath::Clamp(Site.Look, 0, 11);
	const bool bFlatRoofs = Look == 4 || Look == 10;
	auto WallPaint = [&]() { return FLinearColor(FColor::FromHex(WallsOf[Look][Dice.RandRange(0, 4)])); };
	auto RoofPaint = [&]() { return FLinearColor(FColor::FromHex(RoofsOf[Look][Dice.RandRange(0, 4)])); };
	// (The capital's own piece takes its kit's colours too: north of Mexico stone 192,182,162 with caps and roofs in
	// the roofs' tar; in the plaza town white, with red tile.)
	// (and the far side's kits: their stone, their domes and caps, and the roofs of their great buildings, in their own paints)
	// (and what is one paint in every town, its stone, its copper, its gilding, has stood in the soot as long as the rest: Sooted)
	static const TCHAR* AshlarOf[12] = { TEXT("D9D2C0"), TEXT("D9D2C0"), TEXT("D9D2C0"), TEXT("D9D2C0"), TEXT("D9D2C0"), TEXT("C0B6A2"), TEXT("E4DCC8"),
		TEXT("8E8A80"), TEXT("D6D0C2"), TEXT("E8E2D4"), TEXT("E4DCCA"), TEXT("D9D2C0") };
	static const TCHAR* CapsOf[12] = { TEXT("6FA08C"), TEXT("6FA08C"), TEXT("6FA08C"), TEXT("6FA08C"), TEXT("6FA08C"), TEXT("484644"), TEXT("AC5E40"),
		TEXT("5C646C"), TEXT("4A525E"), TEXT("9CA2A4"), TEXT("E4DCCA"), TEXT("5E8C80") };
	static const TCHAR* LeadsOf[12] = { TEXT("5E5A58"), TEXT("5E5A58"), TEXT("5E5A58"), TEXT("5E5A58"), TEXT("5E5A58"), TEXT("484644"), TEXT("AC5E40"),
		TEXT("5C646C"), TEXT("4A525E"), TEXT("9CA2A4"), TEXT("CEB488"), TEXT("607A60") };
	const FLinearColor Ashlar = Sooted(FLinearColor(FColor::FromHex(AshlarOf[Look])), 0.62f);
	const FLinearColor Verdigris = Sooted(FLinearColor(FColor::FromHex(CapsOf[Look])), 0.55f), RedBrick(FColor::FromHex(TEXT("7A5547")));
	const FLinearColor Sooty(FColor::FromHex(TEXT("3B3532"))), LeadGrey = Sooted(FLinearColor(FColor::FromHex(LeadsOf[Look])), 0.8f), Cobbles(FColor::FromHex(TEXT("8F887A")));
	const FLinearColor Gilding = Sooted(FLinearColor(FColor::FromHex(TEXT("C9A227"))), 0.7f), Paving(FColor::FromHex(TEXT("7C766A"))), Lawn(FColor::FromHex(TEXT("46553A")));
	const FLinearColor LeafDark(FColor::FromHex(TEXT("4F6B3A"))), LeafPale(FColor::FromHex(TEXT("668249"))), Glazing(FColor::FromHex(TEXT("6E7C80")));
	const FLinearColor TowerWhite = Sooted(FLinearColor(FColor::FromHex(TEXT("EFE9DC"))), 0.55f), Ochre = Sooted(FLinearColor(FColor::FromHex(TEXT("B9A27E"))), 0.75f), Rust = Sooted(FLinearColor(FColor::FromHex(Look >= 5 ? LeadsOf[Look] : TEXT("8A3B2A"))), 0.6f);

	// ---- The plan's own frame: its streets run a little off the compass, each town its own way.
	const double Sway = Site.Tier >= 3 ? 10.0 : 24.0; // (a capital's lie nearer the compass, so that its landmark faces the usual eye)
	const double Yaw0 = Dice.FRandRange(-1.0f, 1.0f) * Sway; // which way its long streets run, in degrees east of north
	const double C0 = FMath::Cos(FMath::DegreesToRadians(Yaw0)), S0 = FMath::Sin(FMath::DegreesToRadians(Yaw0));
	// (A and B are along and across its streets, in map units. On the table north is +X and east is +Y.)
	auto MapAt = [&](double A, double B) { return FVector2D(Site.Centre.X + (A * S0 + B * C0), Site.Centre.Y - (A * C0 - B * S0)); };
	auto Stand = [&](double A, double B, double Lift = 0.02) { const FVector2D M = MapAt(A, B); return Site.Ground(M.X, M.Y, Lift); };
	auto BearingOf = [&](double A, double B) { const FVector2D M = MapAt(A, B) - Site.Centre; return FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(M.X, -M.Y)) + 360.0, 360.0); };
	// Ground kept for the buildings the town's owner will give it: a rectangle south of its middle, turned as the map says.
	const double PlotC = FMath::Cos(FMath::DegreesToRadians(Site.PlotsTurn)), PlotS = FMath::Sin(FMath::DegreesToRadians(Site.PlotsTurn));
	auto InPlots = [&](const FVector2D& M)
	{
		if (!Site.bPlots)
		{
			return false;
		}
		const FVector2D D = M - Site.Centre;
		const double X = D.X * PlotC + D.Y * PlotS, Y = -D.X * PlotS + D.Y * PlotC;
		return X > -4.0 && X < 22.0 && Y > Site.PlotsNear - 4.0 && Y < Site.PlotsNear + 11.5;
	};
	auto NearQuay = [&](const FVector2D& M) { return Site.bQuay && FVector2D::DistSquared(M, Site.Quay) < FMath::Square(2.6 * Um); };
	// (release 2, tc.Map.TrueSeats: whether any corner or side of so large a piece of ground lies over the sea. The floors
	// of a capital's blocks stood out over the surf where only their middles were on land.)
	auto OverSea = [&](double A, double B, double HalfA, double HalfB)
	{
		for (int32 Side = 0; Site.Sea && Side < 9; ++Side)
		{
			const FVector2D M = MapAt(A + (Side % 3 - 1) * HalfA, B + (Side / 3 - 1) * HalfB);
			if (Site.Sea(M.X, M.Y))
			{
				return true;
			}
		}
		return false;
	};
	auto CanBuild = [&](double A, double B)
	{
		const FVector2D M = MapAt(A, B);
		return (!Site.Dry || Site.Dry(M.X, M.Y)) && !InPlots(M) && !NearQuay(M) && !OverSea(A, B, 0.42 * Um, 0.42 * Um);
	};
	TArray<FVector>* const AllWindows = Windows;
	// (Not every house keeps a lamp in its window: a great city would be all lamps.)
	const float Lit = Site.Tier >= 3 ? 0.3f : Site.Tier == 2 ? 0.42f : 0.8f;
	// (The far town is laid out exactly as the near one, so that nothing moves when the eye rises past the height
	// where one gives way to the other: it throws the same dice in the same order, and builds fewer pieces. While
	// "bMute" is set a dwelling is reckoned and not built.)
	const bool bFar = Site.bFar;
	bool bMute = false;
	auto Dwelling = [&](double A, double B, double Long, double Wide, double High, double Roof, const FLinearColor& WallCol, const FLinearColor& RoofCol, double Turn, bool bAlwaysLit = false)
	{
		Windows = (bAlwaysLit || Dice.FRand() < Lit) ? AllWindows : nullptr;
		if (!bMute)
		{
			House(Stand(A, B), Long * U, Wide * U, High * U, (bFlatRoofs ? 0.04 : Roof) * U, WallCol, RoofCol, Yaw0 + Turn);
		}
		Windows = AllWindows;
	};
	// (a colour for a far block, from the place's own paints, chosen by where it stands and not by the dice)
	auto PaintAt = [&](const TCHAR* const Paints[5][5], int32 I, int32 J) { return FLinearColor(FColor::FromHex(Paints[Look][((I * 7 + J * 13 + Site.Seed) % 5 + 5) % 5])); };
	auto Tree = [&](double A, double B)
	{
		if (CanBuild(A, B))
		{
			const double High = Dice.FRandRange(0.45f, 0.7f) * U, Round = Dice.FRandRange(0.16f, 0.24f) * U;
			const bool bDark = Dice.FRand() < 0.5f;
			if (!bFar)
			{
				Broadleaf(Stand(A, B), High, Round, bDark ? LeafDark : LeafPale);
			}
		}
	};
	// A street: a chain of short lengths of cobble, each lying on the ground where it is.
	auto Street = [&](double A0, double B0, double A1, double B1, double Wide, bool bAcrossPlots = false)
	{
		if (bFar)
		{
			return; // (a street is not seen from high up)
		}
		const double Long = FMath::Sqrt(FMath::Square(A1 - A0) + FMath::Square(B1 - B0));
		const int32 Lengths = FMath::Max(1, FMath::CeilToInt32(Long / (1.6 * Um)));
		const double Turn = FMath::RadiansToDegrees(FMath::Atan2(B1 - B0, A1 - A0));
		for (int32 K = 0; K < Lengths; ++K)
		{
			const double T = (K + 0.5) / Lengths, A = FMath::Lerp(A0, A1, T), B = FMath::Lerp(B0, B1, T);
			// (a road may cross the ground kept for the owner's buildings: it is flat, and a works can stand beside it)
			const FVector2D M = MapAt(A, B);
			if (bAcrossPlots ? (!Site.Dry || Site.Dry(M.X, M.Y)) : CanBuild(A, B))
			{
				TrimAs = ETrim::Paving;
				Box(Stand(A, B, 0.012), FVector(Long / Lengths * PerMap * 1.06, Wide * U, 0.024 * U), Cobbles, Yaw0 + Turn);
				TrimAs = ETrim::Own;
			}
		}
	};

	// ---- The church, by the country's own manner of building one: a spire, a dome and a bell tower, or onion domes.
	// (Release 2, the far side's own: 3 a tiered tower beside a hall, 4 a castle keep with a red gate before a grove,
	// 5 a white house with a veranda and a tin shed, 6 a domed pavilion on red stone; the railway town takes the
	// east's domes)
	const int32 Manner = Look == 7 ? 3 : Look == 8 ? 4 : Look == 9 ? 5 : Look == 10 ? 6 : Look == 11 ? 2 : Look == 2 || Look == 4 || Look == 6 ? 1 : Look == 3 ? 2 : 0;
	// (and in the walled town's and the timber town's capitals that building, raised, stands in place of Europe's palace)
	const bool bKitLandmark = Look == 7 || Look == 8;
	const FLinearColor KitWall = Sooted(FLinearColor(FColor::FromHex(WallsOf[Look][0])), 0.7f), KitRoof = Sooted(FLinearColor(FColor::FromHex(RoofsOf[Look][0])), 0.66f);
	auto Church = [&](double A, double B, double Size, double Turn, bool bCopper = false)
	{
		const FVector At = Stand(A, B);
		const double R = FMath::DegreesToRadians(Yaw0 + Turn);
		auto Off = [&](double Along, double Across, double Up) { return At + FVector(FMath::Cos(R) * Along - FMath::Sin(R) * Across, FMath::Sin(R) * Along + FMath::Cos(R) * Across, Up) * (Size * U); };
		TrimAs = ETrim::Stone; // (no rows of windows, and no chimneys)
		bTrimStacks = false;
		ON_SCOPE_EXIT { TrimAs = ETrim::Own; bTrimStacks = bStacks; };
		if (Manner == 0)
		{
			House(At, 0.95 * Size * U, 0.46 * Size * U, 0.44 * Size * U, 0.32 * Size * U, Ashlar, LeadGrey, Yaw0 + Turn);
			Box(Off(0.55, 0.0, 0.65), FVector(0.3, 0.3, 1.3) * Size * U, Ashlar, Yaw0 + Turn);
			Pillar(Off(0.55, 0.0, 1.3), 0.23 * Size * U, 0.0, 0.95 * Size * U, bCopper ? Verdigris : LeadGrey, 4);
			Pillar(Off(0.55, 0.0, 2.25), 0.025 * Size * U, 0.0, 0.2 * Size * U, Gilding, 4);
		}
		else if (Manner == 1)
		{
			House(At, 0.9 * Size * U, 0.5 * Size * U, 0.42 * Size * U, 0.16 * Size * U, TowerWhite, FLinearColor(FColor::FromHex(TEXT("B4552F"))), Yaw0 + Turn);
			Pillar(Off(-0.2, 0.0, 0.5), 0.2 * Size * U, 0.2 * Size * U, 0.16 * Size * U, TowerWhite, 10);
			Ball(Off(-0.2, 0.0, 0.66), FVector(0.46, 0.46, 0.4) * Size * U, Sooted(FLinearColor(FColor::FromHex(TEXT("B4552F"))), 0.6f), 4, 10);
			Box(Off(0.58, 0.3, 0.95), FVector(0.24, 0.24, 1.9) * Size * U, TowerWhite, Yaw0 + Turn);
			Pillar(Off(0.58, 0.3, 1.9), 0.2 * Size * U, 0.0, 0.34 * Size * U, Sooted(FLinearColor(FColor::FromHex(TEXT("B4552F"))), 0.6f), 4);
		}
		else if (Manner == 3)
		{
			// The walled town's: a hall under grey-blue tile, and beside it a tower of five tiers, each under its own eaves.
			House(At, 0.9 * Size * U, 0.52 * Size * U, 0.3 * Size * U, 0.2 * Size * U, KitWall, KitRoof, Yaw0 + Turn);
			double KUp = 0.0;
			for (int32 KRung = 0; KRung < 5; ++KRung)
			{
				const double KBody = 0.2 - 0.025 * KRung, KRise = KRung == 0 ? 0.34 : 0.24;
				Pillar(Off(0.62, 0.32, KUp), KBody * Size * U, KBody * Size * U, KRise * Size * U, KitWall, 8);
				KUp += KRise;
				Pillar(Off(0.62, 0.32, KUp), (KBody + 0.1) * Size * U, KBody * 0.7 * Size * U, 0.07 * Size * U, KitRoof, 8);
				KUp += 0.05;
			}
			Pillar(Off(0.62, 0.32, KUp), 0.03 * Size * U, 0.0, 0.22 * Size * U, Gilding, 6);
		}
		else if (Manner == 4)
		{
			// The timber town's: a keep of three white storeys, each under wide dark eaves, on a stone base, with a red
			// gate before a grove beside it.
			const FLinearColor KStone = Sooted(FLinearColor(FColor::FromHex(TEXT("8F8B80"))), 0.68f), KPlaster = Sooted(FLinearColor(FColor::FromHex(TEXT("E0DACC"))), 0.68f), KGate = Sooted(FLinearColor(FColor::FromHex(TEXT("B8452E"))), 0.68f);
			Box(Off(0.0, 0.0, 0.15), FVector(0.86, 0.74, 0.3) * Size * U, KStone, Yaw0 + Turn);
			double KUp = 0.3;
			for (int32 KStorey = 0; KStorey < 3; ++KStorey)
			{
				const double KLong = 0.66 - 0.14 * KStorey, KWide = 0.56 - 0.12 * KStorey, KRise = 0.24;
				Box(Off(0.0, 0.0, KUp + KRise * 0.5), FVector(KLong, KWide, KRise) * Size * U, KPlaster, Yaw0 + Turn);
				KUp += KRise;
				Box(Off(0.0, 0.0, KUp + 0.02), FVector(KLong + 0.16, KWide + 0.16, 0.04) * Size * U, KitRoof, Yaw0 + Turn);
				KUp += 0.04;
			}
			House(Off(0.0, 0.0, KUp), 0.34 * Size * U, 0.26 * Size * U, 0.06 * Size * U, 0.2 * Size * U, KPlaster, KitRoof, Yaw0 + Turn);
			for (const double KSide : { -1.0, 1.0 })
			{
				Pillar(Off(-0.95, 0.55 + KSide * 0.22, 0.0), 0.025 * Size * U, 0.022 * Size * U, 0.46 * Size * U, KGate, 6);
			}
			Box(Off(-0.95, 0.55, 0.47), FVector(0.06, 0.62, 0.045) * Size * U, KGate, Yaw0 + Turn);
			Box(Off(-0.95, 0.55, 0.39), FVector(0.04, 0.48, 0.03) * Size * U, KGate, Yaw0 + Turn);
			if (!bFar)
			{
				Broadleaf(Off(-1.3, 0.35, 0.0), 0.55 * Size * U, 0.2 * Size * U, LeafDark);
				Broadleaf(Off(-1.35, 0.75, 0.0), 0.62 * Size * U, 0.22 * Size * U, LeafDark);
				Broadleaf(Off(-1.55, 0.55, 0.0), 0.5 * Size * U, 0.19 * Size * U, LeafPale);
			}
		}
		else if (Manner == 5)
		{
			// Thatch and tin's: one white house with a veranda all round under its tin, and a long tin shed beside it.
			const FLinearColor KWhite = Sooted(FLinearColor(FColor::FromHex(TEXT("E8E2D4"))), 0.62f), KTin = Sooted(FLinearColor(FColor::FromHex(TEXT("9CA2A4"))), 0.62f);
			House(At, 0.72 * Size * U, 0.5 * Size * U, 0.34 * Size * U, 0.2 * Size * U, KWhite, KTin, Yaw0 + Turn);
			Box(Off(0.0, 0.0, 0.3), FVector(0.96, 0.78, 0.025) * Size * U, KTin, Yaw0 + Turn);
			for (const double KX : { -0.46, 0.46 })
			{
				for (const double KY : { -0.37, 0.37 })
				{
					Pillar(Off(KX, KY, 0.0), 0.015 * Size * U, 0.015 * Size * U, 0.29 * Size * U, KWhite, 4);
				}
			}
			House(Off(0.0, 0.85, 0.0), 1.1 * Size * U, 0.5 * Size * U, 0.26 * Size * U, 0.1 * Size * U, KTin * 0.85f, KTin, Yaw0 + Turn);
		}
		else if (Manner == 6)
		{
			// The Indian town's: a pavilion of whitewash on a plinth of red stone, its dome swelling above its walls,
			// a small domed kiosk at each corner and a gilt finial.
			const FLinearColor KRedStone = Sooted(FLinearColor(FColor::FromHex(TEXT("B26A50"))), 0.66f), KWhite = Sooted(FLinearColor(FColor::FromHex(TEXT("E4DCCA"))), 0.66f);
			Box(Off(0.0, 0.0, 0.09), FVector(0.9, 0.9, 0.18) * Size * U, KRedStone, Yaw0 + Turn);
			Box(Off(0.0, 0.0, 0.38), FVector(0.58, 0.58, 0.4) * Size * U, KWhite, Yaw0 + Turn);
			Pillar(Off(0.0, 0.0, 0.58), 0.18 * Size * U, 0.18 * Size * U, 0.08 * Size * U, KWhite, 10);
			Ball(Off(0.0, 0.0, 0.74), FVector(0.48, 0.48, 0.52) * Size * U, KWhite, 5, 10);
			Pillar(Off(0.0, 0.0, 0.99), 0.02 * Size * U, 0.0, 0.16 * Size * U, Gilding, 4);
			for (const double KX : { -0.26, 0.26 })
			{
				for (const double KY : { -0.26, 0.26 })
				{
					Pillar(Off(KX, KY, 0.58), 0.05 * Size * U, 0.05 * Size * U, 0.12 * Size * U, KWhite, 6);
					Ball(Off(KX, KY, 0.73), FVector(0.12, 0.12, 0.13) * Size * U, KWhite, 3, 6);
				}
			}
		}
		else
		{
			Box(Off(0.0, 0.0, 0.26), FVector(0.7, 0.62, 0.52) * Size * U, TowerWhite, Yaw0 + Turn);
			for (int32 Dome = 0; Dome < 3; ++Dome)
			{
				// (the middle dome stands on a tall drum, so that it is seen over the roofs round it)
				const double Along = Dome == 0 ? 0.0 : (Dome == 1 ? 0.24 : -0.24), Big = Dome == 0 ? 1.0 : 0.6, Drum = Dome == 0 ? 0.95 : 0.22;
				Pillar(Off(Along, 0.0, 0.52), 0.11 * Big * Size * U, 0.1 * Big * Size * U, Drum * Size * U, TowerWhite, 8);
				Ball(Off(Along, 0.0, 0.52 + Drum + 0.08 * Big), FVector(0.3, 0.3, 0.34) * Big * Size * U, Dome == 0 ? Gilding : Verdigris, 5, 8);
				Pillar(Off(Along, 0.0, 0.52 + Drum + 0.24 * Big), 0.02 * Size * U, 0.0, 0.16 * Big * Size * U, Gilding, 4);
			}
		}
	};
	// The works: a long shed with a saw-toothed annex and a stack, the stack taller for a place of much industry.
	// (The first of them are wrecks where the place has factories bombed out or burnt: see below.)
	int32 WorksBuilt = 0;
	auto Works = [&](double A, double B, double Turn)
	{
		if (!CanBuild(A, B))
		{
			return;
		}
		const FVector At = Stand(A, B);
		const double R = FMath::DegreesToRadians(Yaw0 + Turn);
		auto Off = [&](double Along, double Across, double Up) { return At + FVector(FMath::Cos(R) * Along - FMath::Sin(R) * Across, FMath::Sin(R) * Along + FMath::Cos(R) * Across, Up) * U; };
		if (WorksBuilt++ < Site.Ruined)
		{
			// A wreck: the shed's walls standing to different heights round a burnt-out floor, the roof gone but
			// for a fallen length of it, the annex down, the stack broken off short and cold, rubble thrown out
			// round it and the ground scorched. (Its dice are its own, so that the rest of the town stands where it did.)
			FRandomStream Chance(Site.Seed * 131 + WorksBuilt * 17 + 5);
			const FLinearColor Charred(FColor::FromHex(TEXT("2B2725"))), BurntBrick(FColor::FromHex(TEXT("59423A"))), Ash(FColor::FromHex(TEXT("6E6A64"))), Scorch(FColor::FromHex(TEXT("37312B")));
			// (The art director's ruling: from working height a brown wreck on brown ground did not say "bombed".
			// It lies in an apron of pale rubble and ash, half again as wide as the building, ragged at its edge,
			// with the dark shell inside it and a scorched heart under the shell.)
			const FLinearColor Rubble(FColor(150, 145, 135));
			for (int32 Patch = 0; Patch < (bFar ? 7 : 16); ++Patch)
			{
				const double Angle = Chance.FRand() * 2.0 * PI, Out = (Patch == 0 ? 0.0 : 0.5 + 0.8 * Chance.FRand()), Big = (Patch == 0 ? 1.15 : 0.34 + 0.4 * Chance.FRand());
				Pillar(At + FVector(FMath::Cos(Angle) * Out * 1.25, FMath::Sin(Angle) * Out * 1.05, 0.004 + 0.0006 * Patch) * U + Off(0.0, 0.3, 0.0) - At, Big * U, Big * 0.9 * U, 0.008 * U,
					Patch % 3 == 0 ? Rubble : Patch % 3 == 1 ? Rubble * 1.08f : Rubble * 0.9f, 7 + Patch % 3);
			}
			Pillar(Off(0.0, 0.1, 0.016), 0.62 * U, 0.55 * U, 0.006 * U, Scorch, 9);
			if (bFar)
			{
				Box(Off(0.0, 0.0, 0.14), FVector(1.5, 0.8, 0.28) * U, BurntBrick, Yaw0 + Turn);
				Box(Off(0.0, 0.0, 0.285), FVector(1.36, 0.66, 0.01) * U, Charred, Yaw0 + Turn);
				Pillar(Off(0.95, 0.0, 0.0), 0.13 * U, 0.11 * U, 0.55 * U, BurntBrick, 6);
				return;
			}
			// (the walls, in lengths that stand to different heights; the corners stand highest)
			for (int32 Side = 0; Side < 2; ++Side)
			{
				for (int32 Piece = 0; Piece < 5; ++Piece)
				{
					const double High = (Piece == 0 || Piece == 4 ? 0.46 : 0.16 + 0.26 * Chance.FRand()) * U;
					Box(Off((Piece - 2) * 0.3, (Side == 0 ? -1.0 : 1.0) * 0.38, 0.0) + FVector(0.0, 0.0, High * 0.5), FVector(0.3 * U, 0.05 * U, High), Piece % 2 == 0 ? BurntBrick : BurntBrick * 0.82f, Yaw0 + Turn);
				}
				const double Gable = (0.3 + 0.3 * Chance.FRand()) * U;
				Box(Off((Side == 0 ? -1.0 : 1.0) * 0.73, 0.0, 0.0) + FVector(0.0, 0.0, Gable * 0.5), FVector(0.05 * U, 0.76 * U, Gable), BurntBrick * 0.9f, Yaw0 + Turn);
			}
			Box(Off(0.0, 0.0, 0.02), FVector(1.4, 0.7, 0.04) * U, Charred, Yaw0 + Turn); // the burnt-out floor
			Box(Off(-0.3, 0.05, 0.17), FVector(0.62, 0.5, 0.03) * U, Sooty, Yaw0 + Turn + 8.0, 27.0); // a length of the roof, fallen in
			for (int32 Beam = 0; Beam < 3; ++Beam)
			{
				Box(Off(0.15 + 0.2 * Beam, 0.02 * Beam, 0.1 + 0.05 * Beam), FVector(0.05, 0.74, 0.04) * U, Charred, Yaw0 + Turn + 14.0 * (Beam - 1), 9.0 * Beam);
			}
			// The annex, down: a low heap with one slab of its roof lying across it.
			Box(Off(0.0, 0.95, 0.06), FVector(1.15, 0.66, 0.12) * U, Ash * 0.8f, Yaw0 + Turn);
			Box(Off(0.12, 0.95, 0.15), FVector(0.7, 0.5, 0.03) * U, Sooty, Yaw0 + Turn - 6.0, 16.0);
			// The stack: broken off short, with its top lying beside it.
			const double Stump = (0.42 + 0.18 * Chance.FRand()) * U;
			Pillar(Off(0.95, 0.0, 0.0), 0.13 * U, 0.115 * U, Stump, BurntBrick, 7);
			Box(Off(1.3, 0.28, 0.05), FVector(0.55, 0.16, 0.1) * U, BurntBrick * 0.85f, Yaw0 + Turn + 34.0);
			// Rubble thrown out round it, and two craters in the yard.
			for (int32 Lump = 0; Lump < 10; ++Lump)
			{
				const double Angle = Chance.FRand() * 2.0 * PI, Out = 0.75 + 0.5 * Chance.FRand(), Big = 0.06 + 0.1 * Chance.FRand();
				Box(At + FVector(FMath::Cos(Angle) * Out * 1.1, FMath::Sin(Angle) * Out * 0.8, Big * 0.3) * U, FVector(Big * 1.4, Big, Big * 0.6) * U,
					Lump % 3 == 0 ? Ash : Lump % 3 == 1 ? BurntBrick : Charred, Chance.FRand() * 180.0);
			}
			for (int32 Hole = 0; Hole < 2; ++Hole)
			{
				const double Angle = Chance.FRand() * 2.0 * PI;
				const FVector Hit = At + FVector(FMath::Cos(Angle) * 1.25, FMath::Sin(Angle) * 1.0, 0.0) * U;
				Pillar(Hit + FVector(0.0, 0.0, 0.006 * U), 0.2 * U, 0.17 * U, 0.02 * U, Ash * 0.7f, 9);
				Pillar(Hit + FVector(0.0, 0.0, 0.012 * U), 0.12 * U, 0.1 * U, 0.016 * U, Charred, 8);
			}
			return;
		}
		TrimAs = ETrim::Works;
		ON_SCOPE_EXIT { TrimAs = ETrim::Own; };
		House(At, 1.5 * U, 0.8 * U, 0.5 * U, 0.22 * U, RedBrick, Sooty, Yaw0 + Turn);
		Box(Off(0.0, 0.95, 0.2), FVector(1.2, 0.7, 0.4) * U, RedBrick, Yaw0 + Turn);
		for (int32 Tooth = 0; Tooth < 3 && !bFar; ++Tooth)
		{
			Box(Off((Tooth - 1) * 0.4, 0.95, 0.46), FVector(0.3, 0.7, 0.1) * U, Glazing, Yaw0 + Turn, 18.0);
		}
		const double Tall = (1.3 + 0.1 * FMath::Min(Site.Factories, 6)) * U;
		Pillar(Off(0.95, 0.0, 0.0), 0.13 * U, 0.09 * U, Tall, RedBrick, 7);
		if (OutChimneys)
		{
			OutChimneys->Add(Off(0.95, 0.0, 0.0) + FVector(0.0, 0.0, Tall));
		}
	};

	// (a landmark in a packed capital is built smaller, by as much as its own breadth asks, to stand in its small square)
	static const double FitsSmallSquare[10] = { 0.86, 0.9, 0.71, 0.84, 0.86, 0.68, 0.77, 0.6, 0.86, 0.6 };
	const double LU = U * (Site.bPacked ? FitsSmallSquare[FMath::Clamp(Site.Landmark, 0, 9)] : 1.0);
	// ---- A capital's own great building, known from the air. It stands in the great square.
	auto Landmark = [&](int32 Named, double StandA)
	{
		// (Athens' rock came with the painted towns; without them Athens has the arena, as it always had)
		const int32 Kind = Named == 9 && !bTrim ? 7 : Named;
		// (it stands on the far side of its square and is turned once to face the eye as a campaign begins, which
		// looks north: its front is to the south. The long hall and the arena are stood broadside on.)
		const double LYaw = Yaw0 + 180.0 + (Kind == 5 || Kind == 7 || Kind == 9 ? 90.0 : 0.0);
		const FVector At = Stand(StandA, 0.0, 0.1);
		const double R = FMath::DegreesToRadians(LYaw);
		auto Off = [&](double Along, double Across, double Up) { return At + FVector(FMath::Cos(R) * Along - FMath::Sin(R) * Across, FMath::Sin(R) * Along + FMath::Cos(R) * Across, Up) * LU; };
		auto Palace = [&](double Along, double Across)
		{
			// A long front with a wing at each end, a row of columns before it, and the dome.
			Box(Off(Along, Across, 0.45), FVector(1.5, 2.3, 0.9) * LU, Ashlar, LYaw);
			for (const double Wing : { -1.0, 1.0 })
			{
				Box(Off(Along + 0.25, Across + Wing * 1.35, 0.38), FVector(1.9, 0.55, 0.76) * LU, Ashlar, LYaw);
				Box(Off(Along + 0.25, Across + Wing * 1.35, 0.79), FVector(2.0, 0.65, 0.06) * LU, LeadGrey, LYaw);
			}
			for (int32 Column = 0; Column < 6; ++Column)
			{
				Pillar(Off(Along + 0.86, Across + (Column - 2.5) * 0.36, 0.08), 0.06 * LU, 0.05 * LU, 0.72 * LU, Ashlar, 6);
			}
			Box(Off(Along + 0.86, Across, 0.84), FVector(0.24, 2.1, 0.1) * LU, Ashlar, LYaw);
			Box(Off(Along, Across, 0.93), FVector(1.6, 2.4, 0.06) * LU, LeadGrey, LYaw);
			Pillar(Off(Along, Across, 0.9), 0.5 * LU, 0.5 * LU, 0.35 * LU, Ashlar, 12);
			Ball(Off(Along, Across, 1.25), FVector(1.0, 1.0, 0.9) * LU, Verdigris, 5, 10);
			Pillar(Off(Along, Across, 1.65), 0.06 * LU, 0.0, 0.5 * LU, Gilding, 6);
			if (AllWindows)
			{
				for (int32 K = 0; K < 7; ++K)
				{
					AllWindows->Add(Off(Along + 0.76, Across + (K - 3) * 0.3, 0.52));
					AllWindows->Add(FVector(FMath::Cos(R), FMath::Sin(R), 0.0));
				}
			}
		};
		// (the palaces and the long hall have their rows of windows; a church, a castle, a citadel and an arena are bare stone)
		TrimAs = Kind == 1 || Kind == 2 || Kind == 6 || Kind == 7 || Kind == 9 ? ETrim::Stone : ETrim::Own;
		bTrimStacks = false;
		ON_SCOPE_EXIT { TrimAs = ETrim::Own; bTrimStacks = bStacks; };
		switch (Kind)
		{
		case 1: // a cathedral with two west towers
			House(Off(0.0, 0.0, 0.0), 2.8 * LU, 0.9 * LU, 1.0 * LU, 0.62 * LU, Ashlar, LeadGrey, LYaw);
			House(Off(-0.35, 0.0, 0.0), 0.8 * LU, 1.9 * LU, 0.95 * LU, 0.55 * LU, Ashlar, LeadGrey, LYaw);
			for (const double Side : { -1.0, 1.0 })
			{
				Box(Off(1.5, Side * 0.42, 1.0), FVector(0.5, 0.5, 2.0) * LU, Ashlar, LYaw);
				Pillar(Off(1.5, Side * 0.42, 2.0), 0.36 * LU, 0.0, 1.1 * LU, LeadGrey, 4);
			}
			Pillar(Off(-0.35, 0.0, 1.5), 0.12 * LU, 0.0, 0.9 * LU, Verdigris, 6);
			break;
		case 2: // a castle: a keep within four towers and a wall, on its mound
			Pillar(Off(0.0, 0.0, 0.0), 2.0 * LU, 1.75 * LU, 0.3 * LU, Lawn, 14);
			for (int32 K = 0; K < 4; ++K)
			{
				const double SA = K < 2 ? 1.0 : -1.0, SB = K % 2 == 0 ? 1.0 : -1.0;
				Pillar(Off(SA * 1.1, SB * 1.1, 0.3), 0.3 * LU, 0.28 * LU, 1.0 * LU, Ashlar, 8);
				Pillar(Off(SA * 1.1, SB * 1.1, 1.3), 0.36 * LU, 0.0, 0.5 * LU, Rust, 8);
				Box(Off(K < 2 ? SA * 1.1 : 0.0, K < 2 ? 0.0 : SB * 1.1, 0.62), (K < 2 ? FVector(0.16, 2.2, 0.64) : FVector(2.2, 0.16, 0.64)) * LU, Ashlar, LYaw);
			}
			Box(Off(-1.1, 0.0, 0.62), FVector(0.16, 2.2, 0.64) * LU, Ashlar, LYaw);
			Box(Off(0.0, -1.1, 0.62), FVector(2.2, 0.16, 0.64) * LU, Ashlar, LYaw);
			Box(Off(0.0, 0.0, 1.05), FVector(0.95, 0.95, 1.5) * LU, Ashlar, LYaw);
			Pillar(Off(0.0, 0.0, 1.8), 0.72 * LU, 0.0, 0.7 * LU, Rust, 4);
			Pillar(Off(0.0, 0.0, 2.5), 0.03 * LU, 0.0, 0.5 * LU, Gilding, 4);
			break;
		case 3: // a parliament house: a long front with a dome and end pavilions, and a column before it
			Box(Off(-0.4, 0.0, 0.42), FVector(1.0, 3.4, 0.84) * LU, Ashlar, LYaw);
			House(Off(-0.4, 0.0, 0.84), 0.9 * LU, 3.3 * LU, 0.02 * LU, 0.3 * LU, Ashlar, Rust, LYaw + 90.0);
			for (const double End : { -1.0, 1.0 })
			{
				Box(Off(-0.4, End * 1.6, 0.6), FVector(1.25, 0.5, 1.2) * LU, Ashlar, LYaw);
				Pillar(Off(-0.4, End * 1.6, 1.2), 0.42 * LU, 0.0, 0.6 * LU, Rust, 4);
			}
			Pillar(Off(-0.4, 0.0, 0.84), 0.42 * LU, 0.42 * LU, 0.5 * LU, Ashlar, 12);
			Ball(Off(-0.4, 0.0, 1.5), FVector(0.86, 0.86, 1.0) * LU, Rust, 5, 10);
			Pillar(Off(-0.4, 0.0, 2.0), 0.04 * LU, 0.0, 0.6 * LU, Gilding, 5);
			Pillar(Off(1.3, 0.0, 0.0), 0.34 * LU, 0.3 * LU, 0.2 * LU, Ashlar, 10);
			Pillar(Off(1.3, 0.0, 0.2), 0.1 * LU, 0.08 * LU, 2.0 * LU, Ashlar, 8);
			Ball(Off(1.3, 0.0, 2.32), FVector(0.24, 0.24, 0.3) * LU, Gilding, 4, 6);
			break;
		case 4: // a tower of iron lattice on four legs, and the palace beyond it
		{
			Palace(-1.2, 0.0);
			const FLinearColor Iron(FColor::FromHex(TEXT("4A4038")));
			const FVector Foot = Off(1.05, 0.0, 0.0);
			auto Up = [&](double Along, double Across, double High) { return Foot + FVector(FMath::Cos(R) * Along - FMath::Sin(R) * Across, FMath::Sin(R) * Along + FMath::Cos(R) * Across, High) * LU; };
			for (int32 K = 0; K < 4; ++K)
			{
				const double SA = K < 2 ? 1.0 : -1.0, SB = K % 2 == 0 ? 1.0 : -1.0;
				Rod(Up(SA * 0.8, SB * 0.8, 0.0), Up(SA * 0.34, SB * 0.34, 1.3), 0.07 * LU, Iron, 4);
				Rod(Up(SA * 0.34, SB * 0.34, 1.3), Up(SA * 0.14, SB * 0.14, 2.6), 0.055 * LU, Iron, 4);
				Rod(Up(SA * 0.14, SB * 0.14, 2.6), Up(0.0, 0.0, 4.4), 0.04 * LU, Iron, 4);
				Rod(Up(SA * 0.8, SB * 0.8, 0.0), Up(K < 2 ? SA * 0.5 : 0.0, K < 2 ? 0.0 : SB * 0.5, 0.8), 0.04 * LU, Iron, 4);
			}
			Box(Up(0.0, 0.0, 1.3), FVector(0.86, 0.86, 0.1) * LU, Iron, LYaw);
			Box(Up(0.0, 0.0, 2.6), FVector(0.42, 0.42, 0.08) * LU, Iron, LYaw);
			Pillar(Up(0.0, 0.0, 4.4), 0.03 * LU, 0.0, 0.5 * LU, Iron, 4);
			break;
		}
		case 5: // a clock tower beside a long hall on the water-front
			House(Off(-0.2, 0.0, 0.0), 3.2 * LU, 0.85 * LU, 0.9 * LU, 0.3 * LU, Ochre, LeadGrey, LYaw);
			TrimAs = ETrim::Stone;
			Box(Off(1.75, 0.0, 1.5), FVector(0.52, 0.52, 3.0) * LU, Ochre, LYaw);
			Box(Off(1.75, 0.0, 3.1), FVector(0.62, 0.62, 0.36) * LU, Ashlar, LYaw);
			Pillar(Off(1.75, 0.0, 3.28), 0.44 * LU, 0.0, 0.8 * LU, LeadGrey, 4);
			Pillar(Off(1.75, 0.0, 4.08), 0.03 * LU, 0.0, 0.3 * LU, Gilding, 4);
			Box(Off(-1.9, 0.0, 0.7), FVector(0.5, 0.5, 1.4) * LU, Ochre, LYaw);
			Pillar(Off(-1.9, 0.0, 1.4), 0.36 * LU, 0.0, 0.5 * LU, LeadGrey, 4);
			break;
		case 6: // a walled citadel: red walls, towers with green caps, and gold domes within
		{
			const FLinearColor WallRed = Sooted(FLinearColor(FColor::FromHex(TEXT("8E3A30"))), 0.72f), CapGreen = Sooted(FLinearColor(FColor::FromHex(TEXT("3F6A52"))), 0.72f);
			for (int32 K = 0; K < 4; ++K)
			{
				const double SA = K < 2 ? 1.0 : -1.0, SB = K % 2 == 0 ? 1.0 : -1.0;
				Pillar(Off(SA * 1.7, SB * 1.7, 0.0), 0.3 * LU, 0.26 * LU, 1.1 * LU, WallRed, 8);
				Pillar(Off(SA * 1.7, SB * 1.7, 1.1), 0.3 * LU, 0.0, 0.8 * LU, CapGreen, 8);
			}
			for (const double Side : { -1.0, 1.0 })
			{
				Box(Off(Side * 1.7, 0.0, 0.3), FVector(0.18, 3.4, 0.6) * LU, WallRed, LYaw);
				Box(Off(0.0, Side * 1.7, 0.3), FVector(3.4, 0.18, 0.6) * LU, WallRed, LYaw);
			}
			Box(Off(0.0, 0.0, 0.45), FVector(1.3, 1.1, 0.9) * LU, TowerWhite, LYaw);
			for (int32 Dome = 0; Dome < 5; ++Dome)
			{
				const double Along = Dome == 0 ? 0.0 : (Dome < 3 ? 0.42 : -0.42), Across = Dome == 0 ? 0.0 : (Dome % 2 == 1 ? 0.36 : -0.36), Big = Dome == 0 ? 1.0 : 0.62;
				Pillar(Off(Along, Across, 0.9), 0.16 * Big * LU, 0.15 * Big * LU, 0.34 * Big * LU, TowerWhite, 8);
				Ball(Off(Along, Across, 0.9 + 0.46 * Big), FVector(0.44, 0.44, 0.5) * Big * LU, Gilding, 5, 8);
				Pillar(Off(Along, Across, 0.9 + 0.7 * Big), 0.025 * LU, 0.0, 0.24 * Big * LU, Gilding, 4);
			}
			Box(Off(1.0, -0.9, 0.9), FVector(0.4, 0.4, 1.8) * LU, TowerWhite, LYaw);
			Ball(Off(1.0, -0.9, 1.95), FVector(0.36, 0.36, 0.42) * LU, Gilding, 5, 8);
			break;
		}
		case 7: // an arena of the ancients, and a domed temple beside it
		{
			const FLinearColor Travertine = Sooted(FLinearColor(FColor::FromHex(TEXT("CDBF9F"))), 0.62f), Sand = Sooted(FLinearColor(FColor::FromHex(TEXT("B79C6C"))), 0.62f);
			if (bTrim)
			{
				// (Release 2, tc.Map.TrueTowns; the Mac's picture of Rome of 25 December 2026, in which it was a lid of wood.) The
				// arena as it has stood since the ancients: an oval ring of arches, its outer wall whole only on the far side from
				// the eye and broken down in steps, so that the eye looks over the low near side into the bowl: ragged tiers of
				// seats, and at the bottom the bare walls of the cellars. No dice: the rest of the town is what it was.
				constexpr int32 Bays = 32;
				const FColor Deep = FLinearColor(0.012f, 0.010f, 0.009f).ToFColor(true);
				// (paler and greyer than the town's plaster: weathered stone, not boards)
				const FLinearColor Pale = FMath::Lerp(Travertine, FLinearColor(0.34f, 0.33f, 0.30f), 0.55f) * 1.16f;
				auto Tone = [&Pale](float Light) { return FLinearColor(Pale.R * Light, Pale.G * Light, Pale.B * Light).ToFColor(true); };
				// a place on the oval: Rim is 0 at the edge of the arena's floor and 1 at the outer wall
				auto Oval = [&Off](double Turned, double Rim, double Up) { return Off(0.92 + FMath::Lerp(0.72, 1.52, Rim) * FMath::Cos(Turned), FMath::Lerp(0.44, 1.30, Rim) * FMath::Sin(Turned), Up); };
				const FVector Heart = Off(0.92, 0.0, 0.0);
				auto Outward = [&Oval, &Heart](double Turned) { const FVector Way = Oval(Turned, 1.0, 0.0) - Heart; return FVector(Way.X, Way.Y, 0.0).GetSafeNormal(); };
				// how high the outer wall still stands over each bay (four storeys, or what the masons left of it), and nothing where it is gone
				auto Stands = [](int32 Bay)
				{
					const double Far = FMath::Sin(UE_DOUBLE_TWO_PI * (Bay + 0.5) / Bays); // 1 on the far side, -1 toward the eye
					return Far > 0.38 ? 1.04 : Far > 0.05 ? 0.76 : Far > -0.20 ? 0.50 : 0.0;
				};
				for (int32 Bay = 0; Bay < Bays; ++Bay)
				{
					const double From = UE_DOUBLE_TWO_PI * Bay / Bays, To = UE_DOUBLE_TWO_PI * (Bay + 1) / Bays, Mid = 0.5 * (From + To);
					const FVector Out = Outward(Mid);
					const float Worn = 0.80f + 0.34f * TheaterMapTowns::Throw(static_cast<uint32>(Bay), 41u);
					const double Ragged = 0.05 * TheaterMapTowns::Throw(static_cast<uint32>(Bay), 42u);
					// a wall of arches, storey upon storey
					auto Arches = [&](double Rim, double High, int32 Storeys, double Storey)
					{
						Quad(Oval(From, Rim, 0.0), Oval(To, Rim, 0.0), Oval(To, Rim, High), Oval(From, Rim, High), Out, Tone(Worn));
						for (int32 Row = 0; Row < Storeys; ++Row)
						{
							const double A = FMath::Lerp(From, To, 0.24), B = FMath::Lerp(From, To, 0.76), Sill = Storey * Row + 0.03, Head = Storey * (Row + 1) - 0.055;
							Quad(Oval(A, Rim + 0.014, Sill), Oval(B, Rim + 0.014, Sill), Oval(B, Rim + 0.014, Head), Oval(A, Rim + 0.014, Head), Out, Deep);
						}
					};
					const double High = Stands(Bay), Next = Stands((Bay + 1) % Bays);
					if (High > 0.0)
					{
						Arches(1.0, High, High > 0.6 ? 3 : 2, 0.24);
						Quad(Oval(From, 0.93, High), Oval(To, 0.93, High), Oval(To, 1.0, High), Oval(From, 1.0, High), FVector::UpVector, Tone(1.12f * Worn));
						Quad(Oval(From, 0.93, 0.44), Oval(To, 0.93, 0.44), Oval(To, 0.93, High), Oval(From, 0.93, High), -Out, Tone(0.62f * Worn));
					}
					if (FMath::Abs(High - Next) > 0.01)
					{
						// (where the wall breaks off, its end is seen)
						const double Low = FMath::Min(High, Next), Top = FMath::Max(High, Next);
						const FVector Along = Oval(To + 0.1, 1.0, 0.0) - Oval(To, 1.0, 0.0);
						Quad(Oval(To, 0.86, Low), Oval(To, 1.0, Low), Oval(To, 1.0, Top), Oval(To, 0.86, Top), High > Next ? Along : -Along, Tone(0.78f));
					}
					// the inner ring, which stands all the way round, and the corridor's broken vaults between the two
					const double Inner = 0.47 + Ragged;
					if (High <= 0.0)
					{
						Arches(0.86, Inner, 2, 0.225);
					}
					Quad(Oval(From, 0.76, Inner), Oval(To, 0.76, Inner), Oval(To, High > 0.0 ? 0.93 : 0.86, Inner), Oval(From, High > 0.0 ? 0.93 : 0.86, Inner), FVector::UpVector, Tone(0.92f * Worn));
					// the tiers, falling to the floor: each darker than the last, some broken away to the vaults under them
					static const double Rims[5] = { 0.76, 0.55, 0.36, 0.17, 0.0 }, Ups[5] = { 0.44, 0.33, 0.22, 0.14, 0.12 };
					for (int32 Tier = 0; Tier < 4; ++Tier)
					{
						const float Lot = TheaterMapTowns::Throw(static_cast<uint32>(Bay), 50u + static_cast<uint32>(Tier));
						const float Light = Lot < 0.22f ? 0.30f : (0.74f - 0.09f * Tier) * (0.82f + 0.36f * Lot);
						Quad(Oval(From, Rims[Tier + 1], Ups[Tier + 1]), Oval(To, Rims[Tier + 1], Ups[Tier + 1]), Oval(To, Rims[Tier], Ups[Tier]), Oval(From, Rims[Tier], Ups[Tier]), FVector(-Out.X, -Out.Y, 1.6), Tone(Light));
					}
					Quad(Oval(From, 0.0, 0.02), Oval(To, 0.0, 0.02), Oval(To, 0.0, 0.12), Oval(From, 0.0, 0.12), -Out, Tone(0.5f));
				}
				// the floor: dark cellars with their long walls, and a strip of it laid again at one end
				Box(Off(0.92, 0.0, 0.025), FVector(1.44, 0.88, 0.01) * LU, FLinearColor(0.035f, 0.030f, 0.024f), LYaw);
				for (int32 Wall = 0; Wall < 5; ++Wall)
				{
					const double Across = (Wall - 2) * 0.15;
					Box(Off(0.86, Across, 0.065), FVector(1.18 - 2.2 * Across * Across, 0.035, 0.08) * LU, Pale * 0.55f, LYaw);
				}
				Box(Off(1.44, 0.0, 0.11), FVector(0.22, 0.52, 0.02) * LU, Sand * 0.8f, LYaw);
				// the temple: its drum, two steps to a low dome with its eye open to the sky, and its porch of columns toward the eye
				Pillar(Off(-1.6, 0.12, 0.0), 0.78 * LU, 0.78 * LU, 0.62 * LU, Pale * 0.80f, 20);
				Pillar(Off(-1.6, 0.12, 0.62), 0.73 * LU, 0.70 * LU, 0.06 * LU, Pale * 0.6f, 20);
				const FLinearColor Leaden = Sooted(FLinearColor(FColor::FromHex(TEXT("7E7B70"))), 0.5f);
				Ball(Off(-1.6, 0.12, 0.66), FVector(1.32, 1.32, 0.72) * LU, Leaden, 5, 18);
				Pillar(Off(-1.6, 0.12, 0.985), 0.15 * LU, 0.13 * LU, 0.045 * LU, FLinearColor(0.012f, 0.010f, 0.009f), 10);
				House(Off(-1.6, -0.86, 0.44), 0.62 * LU, 1.06 * LU, 0.10 * LU, 0.22 * LU, Pale * 0.9f, Rust, LYaw + 90.0);
				Box(Off(-1.6, -0.72, 0.22), FVector(0.92, 0.30, 0.44) * LU, Pale * 0.6f, LYaw);
				for (int32 Column = 0; Column < 6; ++Column)
				{
					Pillar(Off(-1.6 + (Column - 2.5) * 0.18, -1.12, 0.0), 0.045 * LU, 0.038 * LU, 0.44 * LU, Pale, 6);
				}
				break;
			}
			Pillar(Off(0.9, 0.0, 0.0), 1.55 * LU, 1.5 * LU, 0.75 * LU, Travertine, 22);
			Pillar(Off(0.9, 0.0, 0.752), 1.2 * LU, 1.2 * LU, 0.01 * LU, Sooted(FLinearColor(FColor::FromHex(TEXT("9A8D74"))), 0.66f), 22);
			Pillar(Off(0.9, 0.0, 0.764), 0.7 * LU, 0.7 * LU, 0.01 * LU, Sand, 22);
			Pillar(Off(-1.6, 0.0, 0.0), 0.8 * LU, 0.8 * LU, 0.62 * LU, Travertine, 16);
			Ball(Off(-1.6, 0.0, 0.62), FVector(1.5, 1.5, 0.8) * LU, Sooted(FLinearColor(FColor::FromHex(TEXT("8E8A7C"))), 0.66f), 4, 14);
			House(Off(-0.75, 0.0, 0.0), 0.5 * LU, 1.0 * LU, 0.5 * LU, 0.2 * LU, Travertine, Travertine, LYaw + 90.0);
			break;
		}
		case 9: // a sacred rock over the town, and the marble temple of the ancients on it (only with bTrim)
		{
			constexpr int32 Crags = 26;
			constexpr double Brow = 1.30; // how high the rock's top lies
			const FLinearColor Marble = Sooted(FLinearColor(FColor::FromHex(TEXT("E2D9C4"))), 0.74f), Rock = Sooted(FLinearColor(FColor::FromHex(TEXT("9A917F"))), 0.66f), Dusty = Sooted(FLinearColor(FColor::FromHex(TEXT("B4A585"))), 0.52f);
			// its outline, from the foot (0) to the brow (1): a long rock, ragged, and the way up at its western end
			auto Edge = [&Off](int32 Crag, double Climb, double Up)
			{
				const int32 Which = Crag % Crags;
				const double Turned = UE_DOUBLE_TWO_PI * Which / Crags, Jut = (TheaterMapTowns::Throw(static_cast<uint32>(Which), 61u + (Climb > 0.5 ? 1u : 0u)) - 0.5) * 0.16;
				return Off((FMath::Lerp(2.52, 2.10, Climb) + Jut) * FMath::Cos(Turned), (FMath::Lerp(1.36, 1.08, Climb) + Jut) * FMath::Sin(Turned), Up);
			};
			for (int32 Crag = 0; Crag < Crags; ++Crag)
			{
				const FVector Out = Off(FMath::Cos(UE_DOUBLE_TWO_PI * (Crag + 0.5) / Crags), FMath::Sin(UE_DOUBLE_TWO_PI * (Crag + 0.5) / Crags), 0.35) - Off(0.0, 0.0, 0.0);
				const float Sunned = 0.66f + 0.62f * TheaterMapTowns::Throw(static_cast<uint32>(Crag), 63u);
				const double Ledge = 0.46 + 0.22 * TheaterMapTowns::Throw(static_cast<uint32>(Crag), 64u), NextLedge = 0.46 + 0.22 * TheaterMapTowns::Throw(static_cast<uint32>((Crag + 1) % Crags), 64u);
				// scree and scrub, then bare cliff, then the old wall along the brow
				Quad(Edge(Crag, 0.0, 0.0), Edge(Crag + 1, 0.0, 0.0), Edge(Crag + 1, 0.55, NextLedge), Edge(Crag, 0.55, Ledge), Out, FLinearColor(Rock.R * 0.72f * Sunned, Rock.G * 0.80f * Sunned, Rock.B * 0.62f * Sunned).ToFColor(true));
				Quad(Edge(Crag, 0.55, Ledge), Edge(Crag + 1, 0.55, NextLedge), Edge(Crag + 1, 1.0, Brow - 0.10), Edge(Crag, 1.0, Brow - 0.10), Out, FLinearColor(Rock.R * Sunned, Rock.G * Sunned, Rock.B * Sunned).ToFColor(true));
				Quad(Edge(Crag, 1.0, Brow - 0.10), Edge(Crag + 1, 1.0, Brow - 0.10), Edge(Crag + 1, 1.0, Brow + 0.05), Edge(Crag, 1.0, Brow + 0.05), Out, FLinearColor(Marble.R * 0.62f * Sunned, Marble.G * 0.60f * Sunned, Marble.B * 0.55f * Sunned).ToFColor(true));
				Quad(Edge(Crag, 1.0, Brow), Edge(Crag + 1, 1.0, Brow), Off(0.0, 0.0, Brow), Off(0.0, 0.0, Brow), FVector::UpVector, FLinearColor(Dusty.R * (0.8f + 0.25f * Sunned), Dusty.G * (0.8f + 0.25f * Sunned), Dusty.B * (0.8f + 0.25f * Sunned)).ToFColor(true));
			}
			// the great temple: steps, a ring of columns, the beam over them, gables at its ends, and no roof, for that was blown away long ago
			const double MiddleA = -0.42, MiddleB = -0.16, Floor = Brow + 0.08;
			Box(Off(MiddleA, MiddleB, Brow + 0.02), FVector(2.06, 1.02, 0.08) * LU, Marble * 0.72f, LYaw);
			Box(Off(MiddleA, MiddleB, Brow + 0.06), FVector(1.96, 0.92, 0.06) * LU, Marble * 0.86f, LYaw);
			for (int32 Along = 0; Along < 13; ++Along)
			{
				for (int32 Across = 0; Across < 6; ++Across)
				{
					if (Along == 0 || Along == 12 || Across == 0 || Across == 5)
					{
						// (the shell of 1687 took three from the middle of the southern side)
						const bool bStump = Across == 0 && Along >= 6 && Along <= 8;
						Pillar(Off(MiddleA + (Along - 6) * 0.152, MiddleB + (Across - 2.5) * 0.158, Floor), 0.044 * LU, 0.035 * LU, (bStump ? 0.12 + 0.05 * (Along - 6) : 0.46) * LU, Marble, 6);
					}
				}
			}
			for (const double Flank : { -1.0, 1.0 })
			{
				if (Flank > 0.0)
				{
					Box(Off(MiddleA, MiddleB + 0.395, Floor + 0.51), FVector(1.92, 0.11, 0.10) * LU, Marble * 0.92f, LYaw);
				}
				else
				{
					Box(Off(MiddleA - 0.55, MiddleB - 0.395, Floor + 0.51), FVector(0.82, 0.11, 0.10) * LU, Marble * 0.92f, LYaw);
					Box(Off(MiddleA + 0.68, MiddleB - 0.395, Floor + 0.51), FVector(0.56, 0.11, 0.10) * LU, Marble * 0.92f, LYaw);
				}
				// (an end: its beam, and the gable over it)
				const double End = MiddleA + Flank * 0.912;
				Box(Off(End, MiddleB, Floor + 0.51), FVector(0.11, 0.90, 0.10) * LU, Marble * 0.92f, LYaw);
				for (const double Toward : { -1.0, 1.0 })
				{
					Quad(Off(End + Toward * 0.05, MiddleB - 0.45, Floor + 0.56), Off(End + Toward * 0.05, MiddleB + 0.45, Floor + 0.56), Off(End + Toward * 0.05, MiddleB, Floor + 0.76), Off(End + Toward * 0.05, MiddleB, Floor + 0.76), Off(Toward, 0.0, 0.0) - Off(0.0, 0.0, 0.0), (Marble * 0.84f).ToFColor(true));
					Quad(Off(End - 0.05, MiddleB + Toward * 0.45, Floor + 0.56), Off(End + 0.05, MiddleB + Toward * 0.45, Floor + 0.56), Off(End + 0.05, MiddleB, Floor + 0.76), Off(End - 0.05, MiddleB, Floor + 0.76), Off(0.0, Toward * 0.4, 1.0) - Off(0.0, 0.0, 0.0), Marble.ToFColor(true));
				}
			}
			// what is left of its hall within
			Box(Off(MiddleA + 0.44, MiddleB, Floor + 0.17), FVector(0.05, 0.52, 0.34) * LU, Marble * 0.7f, LYaw);
			Box(Off(MiddleA + 0.18, MiddleB + 0.24, Floor + 0.13), FVector(0.56, 0.05, 0.26) * LU, Marble * 0.7f, LYaw);
			Box(Off(MiddleA - 0.52, MiddleB + 0.24, Floor + 0.10), FVector(0.44, 0.05, 0.20) * LU, Marble * 0.7f, LYaw);
			// the lesser temple on the northern brow, with its porch, and the gate at the head of the way up
			TArray<FVector>* const Lamps = Windows;
			Windows = nullptr; // (nobody has lit a lamp in it for a long time)
			House(Off(-0.05, 0.70, Brow), 0.72 * LU, 0.34 * LU, 0.36 * LU, 0.09 * LU, Marble * 0.88f, Marble * 0.6f, LYaw);
			Windows = Lamps;
			Box(Off(1.50, 0.16, Brow + 0.18), FVector(0.30, 0.74, 0.36) * LU, Marble * 0.8f, LYaw);
			Box(Off(1.62, 0.16, Brow + 0.42), FVector(0.62, 0.80, 0.07) * LU, Marble * 0.9f, LYaw);
			for (int32 Column = 0; Column < 5; ++Column)
			{
				Pillar(Off(1.86, 0.16 + (Column - 2) * 0.17, Brow), 0.040 * LU, 0.034 * LU, 0.39 * LU, Marble, 6);
				if (Column < 4)
				{
					Pillar(Off(-0.47, 0.565 + Column * 0.09, Brow), 0.026 * LU, 0.022 * LU, 0.36 * LU, Marble, 5);
				}
			}
			break;
		}
		case 8: // a triumphal gate before the palace
			Palace(-1.0, 0.0);
			TrimAs = ETrim::Stone;
			for (const double Side : { -1.0, 1.0 })
			{
				Box(Off(2.0, Side * 0.95, 0.6), FVector(0.5, 0.45, 1.2) * LU, Ashlar, LYaw);
			}
			for (int32 Column = 0; Column < 4; ++Column)
			{
				Pillar(Off(2.0, (Column - 1.5) * 0.36, 0.0), 0.07 * LU, 0.06 * LU, 1.1 * LU, Ashlar, 6);
			}
			Box(Off(2.0, 0.0, 1.25), FVector(0.55, 2.4, 0.3) * LU, Ashlar, LYaw);
			Box(Off(2.0, 0.0, 1.5), FVector(0.3, 0.6, 0.24) * LU, Verdigris, LYaw);
			break;
		default:
			Palace(0.0, 0.0);
			break;
		}
	};

	// ---- The harbour: a quay at the water's edge, warehouses and cranes on it, and ships alongside.
	if (Site.bQuay)
	{
		{
			// Where the water lies beyond the town's last houses, a road runs down to the quay.
			const FVector2D Way = Site.Quay - Site.Centre;
			const double Far = Way.Size();
			if (Far > Reach + 1.0)
			{
				// (the map's east and south, turned into the plan's along and across)
				const double QA = -Way.Y * C0 + Way.X * S0, QB = Way.Y * S0 + Way.X * C0;
				const double From = (Reach - 0.4 * Um) / Far, To = (Far - 0.5 * Um) / Far;
				Street(QA * From, QB * From, QA * To, QB * To, 0.3, true);
				// ...lined with warehouses and sheds, now on this side and now on that, so that the port and its town are one place.
				const double RoadTurn = FMath::RadiansToDegrees(FMath::Atan2(QB, QA));
				double Side = 1.0;
				for (double T = From + 0.5 * Um / Far; T < To - 0.5 * Um / Far; T += 0.66 * Um / Far, Side = -Side)
				{
					const double HA = QA * T - QB / Far * Side * 0.62 * Um, HB = QB * T + QA / Far * Side * 0.62 * Um;
					if (CanBuild(HA, HB))
					{
						const bool bShed = Dice.FRand() < 0.5f;
						Dwelling(HA, HB, bShed ? 1.0 : 0.8, 0.5, bShed ? 0.34 : 0.42, bShed ? 0.16 : 0.26, bShed ? RedBrick : WallPaint(), bShed ? Sooty : RoofPaint(), RoadTurn);
					}
				}
			}
		}
		const double Sea = FMath::DegreesToRadians(Site.SeaBearing);
		const FVector Seaward(FMath::Cos(Sea), FMath::Sin(Sea), 0.0), Shoreline(-FMath::Sin(Sea), FMath::Cos(Sea), 0.0); // (on the table: north is +X, east +Y)
		FVector Edge = Site.Ground(Site.Quay.X, Site.Quay.Y, 0.03);
		if (Site.bQuayLow)
		{
			Edge.Z = FMath::Clamp(Edge.Z, 0.15 * PerMap, 0.32 * PerMap);
		}
		const double ShoreYaw = Site.SeaBearing + 90.0;
		TrimAs = ETrim::Paving;
		Box(Edge - Seaward * (0.25 * U) + FVector(0.0, 0.0, 0.05 * U), FVector(3.4, 0.8, 0.1) * U, Cobbles, ShoreYaw);
		TrimAs = ETrim::Works;
		for (const double Along : { -0.9, 0.5 })
		{
			FVector Shed = Edge - Seaward * (0.95 * U) + Shoreline * (Along * U);
			if (Site.bQuayLow)
			{
				const FVector Behind = (Shed - Edge) / PerMap; // (on the table: north and east of the quay, in the map's units)
				Shed.Z = FMath::Clamp(Site.Ground(Site.Quay.X + Behind.Y, Site.Quay.Y - Behind.X, -0.04).Z, FMath::Max(Edge.Z, Site.QuayBack * PerMap), 1.4 * PerMap);
			}
			House(Shed, 1.1 * U, 0.5 * U, 0.34 * U, 0.16 * U, RedBrick, Sooty, ShoreYaw);
		}
		TrimAs = ETrim::Stone; // (the cranes, the lighthouse and the ships)
		ON_SCOPE_EXIT { TrimAs = ETrim::Own; };
		for (const double Along : { -1.2, 0.0, 1.2 })
		{
			if (bFar)
			{
				break; // (cranes are not seen from high up)
			}
			const FVector Foot = Edge + Shoreline * (Along * U) + FVector(0.0, 0.0, 0.1 * U);
			Pillar(Foot, 0.1 * U, 0.06 * U, 0.95 * U, Sooty, 4);
			Rod(Foot + FVector(0.0, 0.0, 0.9 * U), Foot + Seaward * (0.75 * U) + FVector(0.0, 0.0, 1.2 * U), 0.035 * U, Sooty, 4);
			Rod(Foot + FVector(0.0, 0.0, 0.9 * U), Foot - Seaward * (0.3 * U) + FVector(0.0, 0.0, 0.75 * U), 0.035 * U, Sooty, 4);
		}
		const FLinearColor HullBlack(FColor::FromHex(TEXT("2B2D31"))), FunnelRed(FColor::FromHex(TEXT("9A3A2E")));
		{
			// The lighthouse at the end of the quay: a white tower with a red band, a gallery and a lantern. (Its
			// light is lit by the map at night, where the country is at peace.)
			const FVector Light = Edge + Shoreline * (2.05 * U) - Seaward * (0.1 * U) + FVector(0.0, 0.0, 0.08 * U);
			Pillar(Light, 0.26 * U, 0.22 * U, 0.12 * U, Cobbles, 8);
			Pillar(Light + FVector(0.0, 0.0, 0.12 * U), 0.19 * U, 0.12 * U, 1.5 * U, TowerWhite, 8);
			Pillar(Light + FVector(0.0, 0.0, 0.62 * U), 0.172 * U, 0.152 * U, 0.34 * U, FunnelRed, 8);
			Pillar(Light + FVector(0.0, 0.0, 1.62 * U), 0.2 * U, 0.2 * U, 0.05 * U, Sooty, 8);
			Pillar(Light + FVector(0.0, 0.0, 1.67 * U), 0.1 * U, 0.1 * U, 0.2 * U, FLinearColor(FColor::FromHex(TEXT("E9D9A0"))), 6);
			Pillar(Light + FVector(0.0, 0.0, 1.87 * U), 0.14 * U, 0.0, 0.15 * U, Sooty, 6);
			if (OutBeacon)
			{
				*OutBeacon = Light + FVector(0.0, 0.0, 1.78 * U);
			}
		}
		// Two merchant ships lying alongside: a black hull, a white house amidships, a funnel and two masts.
		for (const double Along : { -1.05, 1.15 })
		{
			if ((Site.Berths & (Along < 0.0 ? 1 : 2)) == 0)
			{
				continue; // (release 2, tc.Map.TrueQuays: she would lie on the beach)
			}
			const FVector Berth = Edge + Seaward * (0.72 * U) + Shoreline * (Along * U);
			const FVector Afloat(Berth.X, Berth.Y, Site.bQuayLow ? 0.03 * PerMap : Edge.Z - 0.02 * U);
			const double Long = 1.9 * U;
			Slab(Afloat, Long, ShoreYaw, HullPlan(0.2), 0.0, 0.085, HullBlack);
			Slab(Afloat, Long, ShoreYaw, HullPlan(0.16), 0.085, 0.092, DeckPlanks);
			Box(Afloat + Shoreline * (-0.08 * Long) + FVector(0.0, 0.0, 0.13 * Long), FVector(0.2, 0.13, 0.08) * Long, TowerWhite, ShoreYaw);
			Pillar(Afloat + Shoreline * (-0.12 * Long) + FVector(0.0, 0.0, 0.17 * Long), 0.028 * Long, 0.024 * Long, 0.1 * Long, FunnelRed, 7);
			for (const double Mast : { -0.32, 0.26 })
			{
				if (!bFar)
				{
					Pillar(Afloat + Shoreline * (Mast * Long) + FVector(0.0, 0.0, 0.09 * Long), 0.008 * Long, 0.005 * Long, 0.2 * Long, Sooty, 4);
				}
			}
		}
	}

	// ---- A small place, and a town: a church and its streets.
	if (Site.Tier <= 1)
	{
		const bool bTown = Site.Tier == 1;
		const double End = Reach - 0.55 * Um;
		int32 FarCount = 0;
		Street(-End, 0.0, End, 0.0, 0.2);
		if (bTown)
		{
			Street(0.0, -End * 0.8, 0.0, End * 0.8, 0.18);
		}
		if (CanBuild(0.55 * Um, 0.62 * Um))
		{
			Church(0.55 * Um, 0.62 * Um, bTown ? 1.0 : 0.72, 0.0);
		}
		// Houses along the street, a row on either side, gable to the road; and along the cross street of a town.
		for (int32 Row = 0; Row < (bTown ? 2 : 1); ++Row)
		{
			for (const double Side : { -1.0, 1.0 })
			{
				for (double Along = -End + 0.5 * Um; Along < End - 0.2 * Um; Along += Dice.FRandRange(0.92f, 1.2f) * Um)
				{
					const double Back = Side * Dice.FRandRange(0.5f, 0.66f) * Um;
					const double A = Row == 0 ? Along : Back, B = Row == 0 ? Back : Along * 0.8;
					if ((Row == 1 && FMath::Abs(Along) < 0.75 * Um) || (Row == 0 && bTown && FMath::Abs(Along) < 0.5 * Um))
					{
						continue; // (the crossing is kept open)
					}
					if (FVector2D(A - 0.55 * Um, B - 0.62 * Um).SizeSquared() < FMath::Square(0.95 * Um) || !CanBuild(A, B))
					{
						continue; // the church stands there
					}
					// (from high up every other house of a small place is enough, each a little larger)
					bMute = bFar && (++FarCount % 2 == 0);
					Dwelling(A, B, Dice.FRandRange(0.62f, 0.9f) * (bFar ? 1.3 : 1.0), Dice.FRandRange(0.42f, 0.56f) * (bFar ? 1.2 : 1.0), Dice.FRandRange(0.3f, 0.48f), Dice.FRandRange(0.22f, 0.34f), WallPaint(), RoofPaint(), (Row == 0 ? 90.0 : 0.0) + Dice.FRandRange(-8.0f, 8.0f));
					bMute = false;
					if (Dice.FRand() < 0.4f)
					{
						Tree(A + (Row == 0 ? 0.0 : Side * 0.6 * Um), B + (Row == 0 ? Side * 0.62 * Um : 0.0));
					}
				}
			}
		}
		for (int32 K = 0; K < FMath::Min(Site.Factories, 2); ++K)
		{
			Works(-End * 0.55 + K * 1.9 * Um, -End * 0.78, 0.0);
		}
		if (OutQuarters)
		{
			OutQuarters->Add(Site.Centre);
		}
		return;
	}

	// ---- A city, and a capital: blocks on a grid of streets, closed and tall at the heart, lower terraces round
	// that, and houses standing apart at the edge. Its two avenues cross in its square, running between the blocks;
	// its quarters do not all lie the same way; and its outline is no circle: the town runs out along its roads
	// and railways and stops short between them.
	const bool bCapital = Site.Tier >= 3;
	const bool bPacked = Site.bPacked;
	// (Release 2, grander great cities: Campaign/GrandCity.h. The same town, every house where it stood, with a fuller
	// heart, a turret or a dome on some of its blocks, and gardens at its edge. Europe's kits, the Americas' and the
	// railway town's behind one switch, the far side's four kits behind another; never a packed town, which is built
	// tall already. Nothing of it is thrown on the dice.)
	const bool bGrand = !bPacked && (TheaterGrandCity::FarKit(Look) ? Site.bGrandFar : Site.bGrand);
	// (The far side's kits, behind their own switch: the walled town and the timber town build their accents in tiers
	// under eaves, the Indian town's are its own white domes, and thatch and tin keeps the heart it has: its grander
	// form is its edge.)
	const bool bGrandTall = bGrand && !TheaterGrandCity::LowKit(Look);
	const double PitchA = 1.95 * Um, PitchB = 1.5 * Um; // a block and its street, along and across
	const double BlockA = PitchA - 0.3 * Um, BlockB = PitchB - 0.28 * Um; // the block itself
	// The square: two blocks deep, and four wide before a capital's landmark.
	const int32 SquareDeep = 2, SquareWide = bCapital && !bPacked ? 4 : 2;
	const double SquareHalfA = SquareDeep * 0.5 * PitchA, SquareHalfB = SquareWide * 0.5 * PitchB;
	const double Heart = bCapital ? 0.5 : 0.44, Middle = 0.78;
	// How far the town runs on each bearing: far along the roads that leave it for the provinces round it, a
	// little less along its own avenues, and well short between them. (The works lie out along the west avenue and
	// the station along the east, so those two run further than the others.)
	auto ReachAt = [&](double Bearing)
	{
		if (bPacked)
		{
			return Reach; // (a town packed into a small province fills what ground it has)
		}
		double Star = 0.0;
		for (const double Arm : Site.Arms)
		{
			Star = FMath::Max(Star, FMath::Exp(-FMath::Square(FRotator::NormalizeAxis(Bearing - Arm) / 15.0)));
		}
		for (int32 K = 0; K < 4; ++K)
		{
			const double Weight = K == 3 && Site.Factories > 0 ? 1.0 : (K == 1 ? 0.75 : 0.5);
			Star = FMath::Max(Star, Weight * FMath::Exp(-FMath::Square(FRotator::NormalizeAxis(Bearing - (Yaw0 + 90.0 * K)) / 15.0)));
		}
		// (a capital has a second ring of terraces between its arms, and its arms run a little further)
		const double Out = Reach * (bCapital ? 0.78 + 0.44 * Star : 0.64 + 0.5 * Star);
		// (the armies of the province stand to the north of its town, clear of its roofs: on that side no arm
		// runs out past the town's own measure to meet them)
		return FMath::Abs(FRotator::NormalizeAxis(Bearing - 15.0)) < 50.0 ? FMath::Min(Out, Reach * 1.06) : Out;
	};
	// The square is not all open ground: about a third of it is given to blocks. Before a capital's landmark the
	// near half of the square is only as wide as the avenue's two blocks, with a block standing in each outer
	// corner (where the landmark is not one that fills the square itself); and in a city a block stands in the
	// corner of the square beside its great church.
	const bool bLandmarkFills = !bKitLandmark && (Site.Landmark == 2 || Site.Landmark == 6 || Site.Landmark == 7);
	auto BuiltInSquare = [&](double A, double B)
	{
		if (bPacked)
		{
			return false;
		}
		return bCapital ? (!bLandmarkFills && A < 0.0 && FMath::Abs(B) > PitchB) : (A > 0.0 && B > 0.0);
	};
	auto InSquare = [&](double A, double B) { return FMath::Abs(A) < SquareHalfA && FMath::Abs(B) < SquareHalfB; };
	// (In a packed capital the square is left open on the side the eye looks from, a forecourt one block deep, so
	// that the tall blocks round it do not stand in front of its landmark.)
	auto InForecourt = [&](double A, double B) { return bPacked && bCapital && A < -SquareHalfA && A > -SquareHalfA - PitchA && FMath::Abs(B) < SquareHalfB; };
	const FLinearColor CobbleDark(FColor::FromHex(TEXT("777166"))), Earth(FColor::FromHex(TEXT("67664F")));
	const FLinearColor Leads = Look == 2 || Look == 4 || Look >= 5 ? FLinearColor(FColor::FromHex(RoofsOf[Look][0])) : LeadGrey;

	// The square, its two avenues, and what stands in it.
	Street(-ReachAt(Yaw0 + 180.0) + 0.3 * Um, 0.0, ReachAt(Yaw0) - 0.3 * Um, 0.0, 0.3);
	Street(0.0, -ReachAt(Yaw0 + 270.0) + 0.3 * Um, 0.0, ReachAt(Yaw0 + 90.0) - 0.3 * Um, 0.3);
	if (OutAvenues && !bFar && !bPacked && Look != 9)
	{
		// (Release 2, street cars: Campaign/StreetLife.h.) Where a street car may run on each of the four arms of the
		// two avenues just laid: from just outside the square to just short of where the arm's cobble ends unbroken,
		// by the same lengths and the same test Street lays them with. Two points of the map an arm. No dice are
		// thrown and nothing is built: the town is laid out as it was. (None in a packed town, whose avenues are too
		// short, nor in the thatch and tin town.)
		const double AvenueRuns[4] = { ReachAt(Yaw0) - 0.3 * Um, ReachAt(Yaw0 + 90.0) - 0.3 * Um, ReachAt(Yaw0 + 180.0) - 0.3 * Um, ReachAt(Yaw0 + 270.0) - 0.3 * Um };
		for (int32 Spoke = 0; Spoke < 4; ++Spoke)
		{
			const double SpokeA = Spoke == 0 ? 1.0 : Spoke == 2 ? -1.0 : 0.0, SpokeB = Spoke == 1 ? 1.0 : Spoke == 3 ? -1.0 : 0.0;
			double StopAt = 0.0, EndAt = 0.0;
			if (TheaterStreetLife::Arm(Spoke % 2 == 0 ? SquareHalfA : SquareHalfB, AvenueRuns[Spoke], AvenueRuns[(Spoke + 2) % 4], 1.6 * Um,
				[&](double OutBy) { return CanBuild(SpokeA * OutBy, SpokeB * OutBy); }, StopAt, EndAt))
			{
				OutAvenues->Add(MapAt(SpokeA * StopAt, SpokeB * StopAt));
				OutAvenues->Add(MapAt(SpokeA * EndAt, SpokeB * EndAt));
			}
		}
	}
	{
		// (paved a block at a time, all at the height of its middle, leaving out the corners that are built on)
		const FVector Mid = Stand(0.0, 0.0, 0.0);
		TrimAs = ETrim::Paving;
		ON_SCOPE_EXIT { TrimAs = ETrim::Own; };
		for (int32 J = -SquareWide / 2; J < SquareWide / 2; ++J)
		{
			for (int32 I = -SquareDeep / 2; I < SquareDeep / 2; ++I)
			{
				const double A = (I + 0.5) * PitchA, B = (J + 0.5) * PitchB;
				if (!BuiltInSquare(A, B))
				{
					const FVector At = Stand(A, B, 0.0);
					Box(FVector(At.X, At.Y, Mid.Z), FVector(PitchA * PerMap * 1.02, PitchB * PerMap * 1.02, 0.22 * U), Paving, Yaw0);
				}
			}
		}
	}
	if (bPacked && bCapital)
	{
		TrimAs = ETrim::Paving;
		ON_SCOPE_EXIT { TrimAs = ETrim::Own; };
		Box(Stand(-SquareHalfA - 0.5 * PitchA, 0.0, 0.0), FVector(PitchA * PerMap * 1.02, SquareWide * PitchB * PerMap * 1.02, 0.2 * U), Paving, Yaw0);
	}
	if (bCapital)
	{
		const int32 Before = Vertices.Num();
		if (bKitLandmark)
		{
			Church(SquareHalfA * 0.24, 0.0, 2.6, 180.0);
		}
		else
		{
			Landmark(Site.Landmark, SquareHalfA * 0.24);
		}
		if (OutLandmarkTop)
		{
			// (the highest point of it: the tip of its dome or spire, where a flag would be flown from)
			for (int32 K = Before; K < Vertices.Num(); ++K)
			{
				if (K == Before || Vertices[K].Z > OutLandmarkTop->Z)
				{
					*OutLandmarkTop = Vertices[K];
				}
			}
		}
	}
	else
	{
		// The great church on the far side of the square, its tower to the fore; and the town hall beside it.
		Church(SquareHalfA * 0.42, -SquareHalfB * 0.28, 1.6, 180.0);
		Dwelling(-SquareHalfA * 0.42, SquareHalfB * 0.4, 1.1, 0.62, 0.64, 0.26, Ochre, Rust, 90.0, true);
		Box(Stand(-SquareHalfA * 0.42, SquareHalfB * 0.4) + FVector(0.0, 0.0, 0.98 * U), FVector(0.22, 0.22, 0.4) * U, Ochre, Yaw0);
		Pillar(Stand(-SquareHalfA * 0.42, SquareHalfB * 0.4) + FVector(0.0, 0.0, 1.18 * U), 0.17 * U, 0.0, 0.3 * U, Verdigris, 4);
	}
	// The station, out along the east avenue: a long hall with a glazed roof and a clock turret.
	const double StationA = 0.85 * Um, StationB = ReachAt(Yaw0 + 90.0) * 0.8;
	const bool bStation = !bPacked && CanBuild(StationA, StationB);
	if (bStation)
	{
		Dwelling(StationA, StationB, 1.75, 0.62, 0.42, 0.2, Ochre, Glazing, 90.0, true);
		Box(Stand(StationA, StationB) + FVector(0.0, 0.0, 0.64 * U), FVector(0.24, 0.24, 0.44) * U, Ochre, Yaw0);
		Pillar(Stand(StationA, StationB) + FVector(0.0, 0.0, 0.86 * U), 0.19 * U, 0.0, 0.22 * U, LeadGrey, 4);
	}
	auto AtStation = [&](double A, double B) { return bStation && FMath::Square(A - StationA) + FMath::Square(B - StationB) < FMath::Square(1.3 * Um); };
	auto InWorksQuarter = [&](double Ring, double Bearing) { return Ring > 0.48 && FMath::Abs(FRotator::NormalizeAxis(Bearing - (Yaw0 + 270.0))) < 30.0; };
	// (Grander.) A garden about the middle of a block: its lawn, Thick deep and lifted by Lift, where the whole of it
	// lies on ground the town may build on; and, not from high up, its trees. False where there is none.
	auto LayGarden = [&](double A, double B, const TheaterGrandCity::FGarden& Garden, double Lift, double Thick)
	{
		if (!Garden.bLawn)
		{
			return false;
		}
		const double LawnA = A + Garden.A * Um, LawnB = B + Garden.B * Um, HalfLong = 0.5 * Garden.Long * Um, HalfWide = 0.5 * Garden.Wide * Um;
		if (!CanBuild(LawnA, LawnB) || !CanBuild(LawnA - HalfLong, LawnB - HalfWide) || !CanBuild(LawnA - HalfLong, LawnB + HalfWide)
			|| !CanBuild(LawnA + HalfLong, LawnB - HalfWide) || !CanBuild(LawnA + HalfLong, LawnB + HalfWide))
		{
			return false;
		}
		// (The walled town: a lawn lies wholly inside its wall or wholly outside it, never under it.)
		if (Look == 7 && !TheaterGrandCity::ClearOfWall(LawnA - HalfLong, LawnA + HalfLong, LawnB - HalfWide, LawnB + HalfWide, Reach * TheaterGrandCity::WalledRing, TheaterGrandCity::WallClear * Um))
		{
			return false;
		}
		TrimAs = ETrim::Garden;
		Box(Stand(LawnA, LawnB, Lift), FVector(Garden.Long, Garden.Wide, Thick) * U, Lawn, Yaw0);
		TrimAs = ETrim::Own;
		if (!bFar)
		{
			for (int32 K = 0; K < Garden.Trees; ++K)
			{
				const TheaterGrandCity::FTreeSpot& Spot = Garden.Tree[K];
				Broadleaf(Stand(A + Spot.A * Um, B + Spot.B * Um), Spot.High * U, Spot.Round * U, Spot.bDark ? LeafDark : LeafPale);
			}
		}
		return true;
	};

	const int32 Span = FMath::CeilToInt32(Reach * 1.1 / FMath::Min(PitchA, PitchB)) + 1;
	// The parish churches, each in its own quarter of the town and well inside it, so that with the great church
	// (or a capital's landmark) two or three spires stand over the roofs. Their blocks are chosen before any is built.
	TArray<FIntPoint> Parishes;
	{
		const int32 Wanted = bCapital && !bPacked ? 3 : 2;
		static const double QuarterA[3] = { 1.0, -1.0, 1.0 }, QuarterB[3] = { 1.0, -1.0, -1.0 };
		for (int32 Q = 0; Q < Wanted; ++Q)
		{
			double Best = 1.0e9;
			FIntPoint Pick(MAX_int32, 0);
			for (int32 J = -Span; J < Span; ++J)
			{
				for (int32 I = -Span; I < Span; ++I)
				{
					const double A = (I + 0.5) * PitchA, B = (J + 0.5) * PitchB;
					if (A * QuarterA[Q] <= 0.0 || B * QuarterB[Q] <= 0.0 || InSquare(A, B) || InForecourt(A, B))
					{
						continue;
					}
					const double Far = FMath::Sqrt(A * A + B * B), Ring = Far / Reach, Bearing = BearingOf(A, B);
					if (Far > ReachAt(Bearing) * 0.9 - 0.35 * Um || !CanBuild(A, B) || AtStation(A, B) || (!bPacked && Site.Factories > 0 && InWorksQuarter(Ring - 0.06, Bearing)))
					{
						continue;
					}
					const double Score = FMath::Abs(Ring - (bPacked ? 0.66 : 0.46));
					if (Score < Best)
					{
						Best = Score;
						Pick = FIntPoint(I, J);
					}
				}
			}
			if (Pick.X != MAX_int32)
			{
				Parishes.Add(Pick);
			}
		}
	}

	int32 FactoriesLeft = bPacked ? 0 : FMath::Clamp(Site.Factories, 0, 6);
	TArray<FVector2D> Bright;
	for (int32 J = -Span; J < Span; ++J)
	{
		for (int32 I = -Span; I < Span; ++I)
		{
			const double A = (I + 0.5) * PitchA, B = (J + 0.5) * PitchB;
			const bool bSquareCorner = InSquare(A, B) && BuiltInSquare(A, B);
			if ((InSquare(A, B) && !bSquareCorner) || InForecourt(A, B))
			{
				continue; // the square
			}
			const double Far = FMath::Sqrt(A * A + B * B), Ring = Far / Reach, Bearing = BearingOf(A, B);
			const double Limit = ReachAt(Bearing);
			if (Far > Limit * (0.96 + 0.08 * Dice.FRand()) - 0.35 * Um || !CanBuild(A, B))
			{
				continue; // beyond the town, or in the water, or ground kept for something else
			}
			if (AtStation(A, B))
			{
				continue; // the station stands there
			}
			const bool bParish = Parishes.Contains(FIntPoint(I, J));
			// The works quarter, out along the west avenue: a shed and a stack for each factory.
			if (FactoriesLeft > 0 && !bParish && InWorksQuarter(Ring, Bearing))
			{
				Works(A, B, (FactoriesLeft % 2) * 90.0);
				--FactoriesLeft;
				continue;
			}
			// How near this block is to the town's edge on its own bearing: the town thins out there, wherever
			// that edge lies.
			const double Local = Far / Limit;
			// (release 2, tc.Map.TrueSeats: a block that would reach out over the sea has no floor and no terraces, only houses
			// standing apart on what is dry of it)
			const bool bAshore = !OverSea(A, B, PitchA * 0.52, PitchB * 0.52);
			// The floor of the town: cobbles that meet the next block's at the heart, and toward the edge a smaller
			// and lower patch of trodden earth under each block, so that the town has no hard square edge.
			const double Fade = bPacked ? 0.8 * FMath::SmoothStep(0.66, 1.0, Ring) : FMath::Max(FMath::SmoothStep(Heart * 0.85, Middle, Ring), FMath::SmoothStep(0.6, 0.94, Local));
			if (Fade < 0.97 && bAshore)
			{
				TrimAs = ETrim::Paving;
				Box(Stand(A, B, 0.0), FVector(FMath::Lerp(PitchA, BlockA, Fade) * PerMap * 1.02, FMath::Lerp(PitchB, BlockB, Fade) * PerMap * 1.02, FMath::Lerp(0.2, 0.06, Fade) * U),
					FMath::Lerp(CobbleDark, Earth, static_cast<float>(Fade)), Yaw0);
				TrimAs = ETrim::Own;
			}
			// A parish church, its copper spire over the roofs.
			if (bParish)
			{
				Church(A, B, 1.42, 180.0, true);
				continue;
			}
			// Which way this quarter's rows lie: one of two directions at right angles, a district at a time.
			const bool bTurned = ((((I >> 1) * 73856093) ^ ((J >> 1) * 19349663) ^ (Site.Seed * 83492791)) & 4) != 0;
			// (A town packed into a small province is built tight and tall: closed blocks round its square, half as
			// tall again, and tall terraces to its edge, with no parks and no houses standing apart.)
			const bool bClosed = bAshore && (bSquareCorner || (bPacked ? (FMath::Abs(A) < SquareHalfA + PitchA && FMath::Abs(B) < SquareHalfB + PitchB) : (Ring < Heart && Local < 0.86)));
			const double Storeys = bPacked ? 1.3 : bGrandTall ? TheaterGrandCity::Storeys(Ring, Heart, Middle) : 1.0;
			if (bClosed)
			{
				// The heart: a closed block, four wings round a courtyard, taller toward the square.
				// (grander: it keeps its cornice to the heart's edge, under a steeper roof)
				const double Tall = bPacked ? 1.45 : bGrandTall ? TheaterGrandCity::HeartTall(Ring / Heart) : FMath::Lerp(1.25, 0.88, FMath::Min(Ring / Heart, 1.0));
				const double BlockRoof = bGrandTall ? TheaterGrandCity::HeartRoof : 0.14;
				bMute = bFar;
				for (const double Side : { -1.0, 1.0 })
				{
					Dwelling(A + Side * (BlockA * 0.5 - 0.21 * Um), B, BlockB / Um, 0.42, Tall * Dice.FRandRange(0.86f, 1.1f), BlockRoof, WallPaint(), Leads, 90.0);
					Dwelling(A, B + Side * (BlockB * 0.5 - 0.21 * Um), BlockA / Um - 0.86, 0.42, Tall * Dice.FRandRange(0.86f, 1.1f), BlockRoof, WallPaint(), Leads, 0.0);
				}
				bMute = false;
				if (bFar)
				{
					// (from high up: the whole block as one piece)
					House(Stand(A, B), BlockA / Um * U, BlockB / Um * U, Tall * U, (bFlatRoofs ? 0.04 : BlockRoof) * U, PaintAt(WallsOf, I, J), Leads, Yaw0);
				}
				else if (bGrandTall && !bSquareCorner)
				{
					// (Grander.) Over the roofs of some of the heart's blocks, chosen by where the block stands: a turret
					// on its corner nearest the square, or a small dome on a drum in its court. Both are lower and
					// smaller than a capital's own dome, and the blocks that stand in the square before it carry
					// neither. Under flat roofs every one of them is a dome. (In the walled town and the timber town
					// the turret is a corner tower under eaves and the dome a hall roof, in the kit's own paints.)
					const TheaterGrandCity::EAccent Crown = TheaterGrandCity::Accent(I, J, Site.Seed);
					const bool bEaves = TheaterGrandCity::EavesKit(Look);
					if (Crown == TheaterGrandCity::EAccent::Turret && !bFlatRoofs)
					{
						const double TurretA = A + (A > 0.0 ? -1.0 : 1.0) * (BlockA * 0.5 - 0.21 * Um), TurretB = B + (B > 0.0 ? -1.0 : 1.0) * (BlockB * 0.5 - 0.21 * Um);
						const double TurretHigh = TheaterGrandCity::TurretTall(Tall) * U;
						const FVector TurretFoot = Stand(TurretA, TurretB);
						Box(TurretFoot + FVector(0.0, 0.0, 0.5 * TurretHigh), FVector(TheaterGrandCity::TurretWide * U, TheaterGrandCity::TurretWide * U, TurretHigh), Ashlar, Yaw0);
						if (bEaves)
						{
							const double UpperFoot = TurretHigh + TheaterGrandCity::EaveStep * U;
							Pillar(TurretFoot + FVector(0.0, 0.0, TurretHigh), (0.5 * TheaterGrandCity::TurretWide + TheaterGrandCity::EaveOut) * U, 0.35 * TheaterGrandCity::TurretWide * U, TheaterGrandCity::EaveDeep * U, Verdigris, 8);
							Box(TurretFoot + FVector(0.0, 0.0, UpperFoot + 0.5 * TheaterGrandCity::UpperTall * U), FVector(TheaterGrandCity::UpperWide, TheaterGrandCity::UpperWide, TheaterGrandCity::UpperTall) * U, Ashlar, Yaw0);
							Pillar(TurretFoot + FVector(0.0, 0.0, UpperFoot + TheaterGrandCity::UpperTall * U), TheaterGrandCity::UpperCapWide * U, 0.0, TheaterGrandCity::UpperCap * U, Verdigris, 8);
						}
						else
						{
							Pillar(TurretFoot + FVector(0.0, 0.0, TurretHigh), TheaterGrandCity::TurretCapWide * U, 0.0, TheaterGrandCity::TurretCap * U, Verdigris, 8);
						}
					}
					else if (Crown != TheaterGrandCity::EAccent::None && bEaves)
					{
						const double HallHigh = TheaterGrandCity::DrumTall(Tall) * U;
						const FVector HallFoot = Stand(A, B);
						Box(HallFoot + FVector(0.0, 0.0, 0.5 * HallHigh), FVector(TheaterGrandCity::DrumWide * U, TheaterGrandCity::DrumWide * U, HallHigh), Ashlar, Yaw0);
						Pillar(HallFoot + FVector(0.0, 0.0, HallHigh), (0.5 * TheaterGrandCity::DrumWide + TheaterGrandCity::HallEave) * U, 0.0, TheaterGrandCity::HallRoof * U, Verdigris, 8);
					}
					else if (Crown != TheaterGrandCity::EAccent::None)
					{
						const double DrumHigh = TheaterGrandCity::DrumTall(Tall) * U;
						const FVector DrumFoot = Stand(A, B);
						Pillar(DrumFoot, 0.5 * TheaterGrandCity::DrumWide * U, 0.5 * TheaterGrandCity::DrumWide * U, DrumHigh, Ashlar, 10);
						Ball(DrumFoot + FVector(0.0, 0.0, DrumHigh), FVector(TheaterGrandCity::DomeWide, TheaterGrandCity::DomeWide, 2.0 * TheaterGrandCity::DomeRise) * U, Verdigris, 4, 10);
						Pillar(DrumFoot + FVector(0.0, 0.0, DrumHigh + TheaterGrandCity::DomeRise * U), 0.03 * U, 0.0, TheaterGrandCity::DomeSpike * U, Gilding, 4);
					}
				}
				if (Dice.FRand() < 0.34f)
				{
					Bright.Add(MapAt(A, B));
				}
			}
			else if (bAshore && (bPacked || Local < (bCapital ? 0.88 : 0.8)))
			{
				if (!bPacked && Dice.FRand() < 0.08f)
				{
					// A park: a lawn with trees round it.
					TrimAs = ETrim::Garden;
					Box(Stand(A, B, 0.015), FVector(1.6, 1.15, 0.03) * U, Lawn, Yaw0);
					TrimAs = ETrim::Own;
					for (int32 K = 0; K < 4; ++K)
					{
						Tree(A + (K < 2 ? -0.5 : 0.5) * Um, B + (K % 2 == 0 ? -0.34 : 0.34) * Um);
					}
					continue;
				}
				bMute = bFar;
				if (bFar)
				{
					// (from high up: each row of a terrace as one long house)
					for (const double Side : { -1.0, 1.0 })
					{
						if (!bTurned)
						{
							House(Stand(A, B + Side * 0.3 * Um), 1.54 * U, 0.42 * U, Storeys * 0.5 * U, (bFlatRoofs ? 0.04 : 0.24) * U, PaintAt(WallsOf, I, J + (Side > 0.0 ? 1 : 0)), PaintAt(RoofsOf, I + (Side > 0.0 ? 2 : 0), J), Yaw0);
						}
						else
						{
							House(Stand(A + Side * 0.42 * Um, B), 1.12 * U, 0.5 * U, Storeys * 0.5 * U, (bFlatRoofs ? 0.04 : 0.24) * U, PaintAt(WallsOf, I, J + (Side > 0.0 ? 1 : 0)), PaintAt(RoofsOf, I + (Side > 0.0 ? 2 : 0), J), Yaw0 + 90.0);
						}
					}
				}
				if (!bTurned)
				{
					// Terraces along the street: two rows of three houses, their gardens between them.
					for (const double Side : { -1.0, 1.0 })
					{
						for (const double Along : { -0.52, 0.0, 0.52 })
						{
							Dwelling(A + Along * Um, B + Side * 0.3 * Um, 0.5, 0.42, Storeys * Dice.FRandRange(0.4f, 0.62f), Dice.FRandRange(0.2f, 0.28f), WallPaint(), RoofPaint(), 0.0);
						}
					}
				}
				else
				{
					// The same turned a quarter round: two rows across the block.
					for (const double Side : { -1.0, 1.0 })
					{
						for (const double Across : { -0.31, 0.31 })
						{
							Dwelling(A + Side * 0.42 * Um, B + Across * Um, 0.56, 0.5, Storeys * Dice.FRandRange(0.4f, 0.62f), Dice.FRandRange(0.2f, 0.28f), WallPaint(), RoofPaint(), 90.0);
						}
					}
				}
				bMute = false;
			}
			else
			{
				// The edge: houses standing apart, each its own way, with trees in their gardens.
				const int32 Homes = Dice.RandRange(1, 3) + (bAshore ? 0 : 1);
				for (int32 K = 0; K < Homes; ++K)
				{
					const double HA = A + Dice.FRandRange(-0.55f, 0.55f) * Um, HB = B + Dice.FRandRange(-0.4f, 0.4f) * Um;
					if (CanBuild(HA, HB))
					{
						bMute = bFar && K > 0;
						Dwelling(HA, HB, Dice.FRandRange(0.62f, 0.9f), Dice.FRandRange(0.42f, 0.56f), Dice.FRandRange(0.3f, 0.46f), Dice.FRandRange(0.22f, 0.32f), WallPaint(), RoofPaint(), Dice.FRandRange(0.0f, 180.0f));
						bMute = false;
					}
				}
				if (Dice.FRand() < 0.6f)
				{
					Tree(A + Dice.FRandRange(-0.7f, 0.7f) * Um, B + Dice.FRandRange(-0.5f, 0.5f) * Um);
				}
				if (bGrand)
				{
					// (Grander.) Most of the edge's houses stand in a garden: a lawn under them, and two trees at its corners.
					// (The lawn stands on the ground and through the patch of trodden earth, where the block has one,
					// to lie a little over it.)
					LayGarden(A, B, TheaterGrandCity::EdgeGarden(I, J, Site.Seed), 0.0, (Fade < 0.97 ? FMath::Lerp(0.2, 0.06, Fade) : 0.0) + 0.04);
				}
			}
		}
	}
	// (Release 2, grander great cities.) The garden suburb: between the roads that leave the town, where its last
	// houses stop short, one more ring of villas, each on its lawn with trees at its corners. It takes no block the
	// loop above may lay, stays inside the town's own measure, keeps off the roads out and the way down to the quay,
	// and thins toward its rim. Chosen by each block's own place: no dice are thrown, and the far town has the same
	// lawns and the first villa of each.
	if (bGrand)
	{
		const double QuayBearing = Site.bQuay ? FMath::RadiansToDegrees(FMath::Atan2(Site.Quay.X - Site.Centre.X, Site.Centre.Y - Site.Quay.Y)) : 0.0;
		for (int32 J = -Span; J < Span; ++J)
		{
			for (int32 I = -Span; I < Span; ++I)
			{
				const double A = (I + 0.5) * PitchA, B = (J + 0.5) * PitchB;
				if (InSquare(A, B) || InForecourt(A, B))
				{
					continue;
				}
				const double Far = FMath::Sqrt(A * A + B * B), Bearing = BearingOf(A, B);
				if (!TheaterGrandCity::InFringe(I, J, Site.Seed, TheaterGrandCity::FringeShare(Far, ReachAt(Bearing), Reach, Um)) || !CanBuild(A, B) || AtStation(A, B))
				{
					continue;
				}
				bool bKeptClear = Site.bQuay && TheaterGrandCity::NearBearing(Bearing, QuayBearing, 14.0);
				for (const double Road : Site.Arms)
				{
					bKeptClear = bKeptClear || TheaterGrandCity::NearBearing(Bearing, Road, 12.0);
				}
				if (bKeptClear)
				{
					continue;
				}
				const TheaterGrandCity::FPlot Parcel = TheaterGrandCity::Plot(I, J, Site.Seed, Lit);
				if (!LayGarden(A, B, Parcel.Garden, 0.015, 0.03))
				{
					continue; // (its lawn would lie over the water or another province's ground)
				}
				for (int32 K = 0; K < Parcel.Villas && (K == 0 || !bFar); ++K)
				{
					const TheaterGrandCity::FVilla& Villa = Parcel.Villa[K];
					const double VillaA = A + Villa.A * Um, VillaB = B + Villa.B * Um;
					if (FMath::Sqrt(VillaA * VillaA + VillaB * VillaB) > TheaterGrandCity::VillaOut * Reach)
					{
						continue;
					}
					Windows = Villa.bLit ? AllWindows : nullptr;
					if (TheaterGrandCity::LowKit(Look))
					{
						// (Thatch and tin: the suburb's villas are white bungalows under tin, each with its veranda.)
						House(Stand(VillaA, VillaB), Villa.Long * U, Villa.Wide * U, Villa.High * U, Villa.Roof * U, Ashlar, Verdigris, Yaw0 + Villa.Turn);
						Box(Stand(VillaA, VillaB) + FVector(0.0, 0.0, TheaterGrandCity::VerandaAt * Villa.High * U),
							FVector(Villa.Long + TheaterGrandCity::VerandaOut, Villa.Wide + TheaterGrandCity::VerandaOut, TheaterGrandCity::VerandaThick) * U, Verdigris, Yaw0 + Villa.Turn);
					}
					else
					{
						House(Stand(VillaA, VillaB), Villa.Long * U, Villa.Wide * U, Villa.High * U, (bFlatRoofs ? 0.04 : Villa.Roof) * U,
							FLinearColor(FColor::FromHex(WallsOf[Look][Villa.Wall])), FLinearColor(FColor::FromHex(RoofsOf[Look][Villa.Tile])), Yaw0 + Villa.Turn);
					}
					Windows = AllWindows;
				}
			}
		}
	}
	// (Release 2) The walled city: its grid inside a square wall of grey brick, a gate tower in the middle of each side
	// where the avenues pass through. It throws no dice, so the far town's wall stands where the near one's does.
	if (Look == 7)
	{
		TArray<FVector>* const KeptWindows = Windows;
		Windows = nullptr;
		const FLinearColor WallBrick(FColor::FromHex(TEXT("7E7A72"))), GateTimber(FColor::FromHex(TEXT("8E5A48")));
		const double WallRing = Reach * 0.9, WallPiece = (bFar ? 2.4 : 1.2) * Um;
		const int32 WallPieces = FMath::Max(2, FMath::CeilToInt32(2.0 * WallRing / WallPiece));
		const double WallEach = 2.0 * WallRing / WallPieces;
		for (int32 WallSide = 0; WallSide < 4; ++WallSide)
		{
			const bool bAcross = WallSide < 2; // (the two sides that lie across the long streets)
			const double WallAt = (WallSide % 2 == 0 ? -1.0 : 1.0) * WallRing;
			for (int32 WallK = 0; WallK < WallPieces; ++WallK)
			{
				const double WallT = -WallRing + (WallK + 0.5) * WallEach;
				if (FMath::Abs(WallT) < 0.45 * Um)
				{
					continue; // (the gate's own place)
				}
				const double WA = bAcross ? WallAt : WallT, WB = bAcross ? WallT : WallAt;
				if (CanBuild(WA, WB))
				{
					Box(Stand(WA, WB, 0.0) + FVector(0.0, 0.0, 0.17 * U), FVector(WallEach * PerMap * 1.04, 0.14 * U, 0.34 * U), WallBrick, Yaw0 + (bAcross ? 90.0 : 0.0));
				}
			}
			const double GateA = bAcross ? WallAt : 0.0, GateB = bAcross ? 0.0 : WallAt;
			if (CanBuild(GateA, GateB))
			{
				Box(Stand(GateA, GateB, 0.0) + FVector(0.0, 0.0, 0.26 * U), FVector(0.5, 0.5, 0.52) * U, WallBrick, Yaw0);
				House(Stand(GateA, GateB, 0.0) + FVector(0.0, 0.0, 0.52 * U), 0.58 * U, 0.46 * U, 0.16 * U, 0.16 * U, GateTimber, KitRoof, Yaw0 + (bAcross ? 90.0 : 0.0));
			}
		}
		Windows = KeptWindows;
	}
	// (Where the plots are kept the ground is left open, a common inside the town, until something is built on it.)
	if (OutQuarters)
	{
		OutQuarters->Add(Site.Centre);
		const int32 Most = bCapital ? 5 : 2;
		for (int32 K = 0; K < Bright.Num() && K < Most; ++K)
		{
			OutQuarters->Add(Bright[K]);
		}
	}
}

// ---------------------------------------------------------------------------- the figures

void FMiniatureMesh::Rifleman(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn)
{
	const FPlacing P(Where, Scale, Turn);
	const FLinearColor Cloth = Moulded(Nation, 0.8f);
	const FLinearColor Dark = Moulded(Nation, 0.5f);
	// Legs and boots, coat, head and helmet. A man is 1.0 tall to the top of his helmet.
	Pillar(P.At(0.0, -0.08, 0.0), 0.075 * Scale, 0.07 * Scale, 0.42 * Scale, Dark, 7);
	Pillar(P.At(0.0, 0.08, 0.0), 0.075 * Scale, 0.07 * Scale, 0.42 * Scale, Dark, 7);
	Pillar(P.At(0.0, 0.0, 0.38), 0.17 * Scale, 0.14 * Scale, 0.42 * Scale, Cloth, 9);
	Ball(P.At(0.0, 0.0, 0.88), FVector(0.2, 0.2, 0.22) * Scale, Skin, 5, 8);
	Ball(P.At(0.0, 0.0, 0.94), FVector(0.29, 0.29, 0.17) * Scale, Dark, 4, 9);
	// The rifle, carried at the slope across the body.
	Rod(P.At(0.14, 0.17, 0.3), P.At(-0.06, 0.1, 1.12), 0.022 * Scale, Gunmetal, 5);
	// A pack on his back.
	Box(P.At(-0.16, 0.0, 0.62), FVector(0.13, 0.24, 0.24) * Scale, Canvas, Turn);
}

void FMiniatureMesh::Tank(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn)
{
	const FPlacing P(Where, Scale, Turn);
	const FLinearColor Hull = Moulded(Nation, 0.74f);
	const FLinearColor Deck = Moulded(Nation, 0.6f);
	// Tracks, with a row of wheels showing; the hull between them; the engine deck; turret, gun and cupola.
	for (const double Side : { -1.0, 1.0 })
	{
		Box(P.At(0.0, Side * 0.62, 0.2), FVector(2.5, 0.3, 0.4) * Scale, Rubber, Turn);
		for (int32 Wheel = 0; Wheel < 5; ++Wheel)
		{
			const double Along = -0.92 + Wheel * 0.46;
			Rod(P.At(Along, Side * 0.74, 0.19), P.At(Along, Side * 0.8, 0.19), 0.15 * Scale, Gunmetal, 8);
		}
	}
	Box(P.At(0.0, 0.0, 0.4), FVector(2.3, 1.0, 0.42) * Scale, Hull, Turn);
	Box(P.At(1.02, 0.0, 0.36), FVector(0.5, 1.0, 0.3) * Scale, Hull, Turn, 24.0); // the sloped front plate
	Box(P.At(-0.72, 0.0, 0.66), FVector(0.8, 0.86, 0.12) * Scale, Deck, Turn);
	Pillar(P.At(0.18, 0.0, 0.61), 0.44 * Scale, 0.38 * Scale, 0.3 * Scale, Hull, 12);
	Rod(P.At(0.5, 0.0, 0.76), P.At(1.75, 0.0, 0.8), 0.05 * Scale, Gunmetal, 7);
	Rod(P.At(0.5, 0.0, 0.76), P.At(0.72, 0.0, 0.77), 0.1 * Scale, Deck, 7); // the mantlet
	Pillar(P.At(0.0, 0.14, 0.9), 0.13 * Scale, 0.12 * Scale, 0.08 * Scale, Deck, 8);
}

void FMiniatureMesh::Lorry(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn)
{
	const FPlacing P(Where, Scale, Turn);
	const FLinearColor Body = Moulded(Nation, 0.74f);
	// Chassis, bonnet and cab, the load under canvas, and four wheels.
	Box(P.At(0.0, 0.0, 0.3), FVector(2.2, 0.7, 0.12) * Scale, Gunmetal, Turn);
	Box(P.At(0.9, 0.0, 0.52), FVector(0.5, 0.62, 0.34) * Scale, Body, Turn);
	Box(P.At(0.42, 0.0, 0.68), FVector(0.5, 0.78, 0.66) * Scale, Body, Turn);
	Box(P.At(0.42, 0.0, 0.86), FVector(0.52, 0.7, 0.2) * Scale, Gunmetal, Turn); // the windows
	Box(P.At(-0.5, 0.0, 0.62), FVector(1.25, 0.86, 0.5) * Scale, Body, Turn);
	Rod(P.At(-1.1, 0.0, 0.92), P.At(0.1, 0.0, 0.92), 0.4 * Scale, Canvas, 9); // the canvas tilt, as a half barrel
	for (const double Side : { -1.0, 1.0 })
	{
		for (const double Along : { 0.82, -0.7 })
		{
			Rod(P.At(Along, Side * 0.36, 0.22), P.At(Along, Side * 0.5, 0.22), 0.22 * Scale, Rubber, 9);
		}
	}
}

void FMiniatureMesh::Horseman(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn)
{
	const FPlacing P(Where, Scale, Turn);
	const FLinearColor Cloth = Moulded(Nation, 0.8f);
	const FLinearColor Dark = Moulded(Nation, 0.5f);
	// The horse: barrel, neck, head, four legs, tail.
	Ball(P.At(0.0, 0.0, 0.78), FVector(1.15, 0.42, 0.5) * Scale, Horsehide, 6, 10);
	Rod(P.At(0.45, 0.0, 0.88), P.At(0.72, 0.0, 1.28), 0.13 * Scale, Horsehide, 7);
	Box(P.At(0.86, 0.0, 1.3), FVector(0.36, 0.16, 0.18) * Scale, Horsehide, Turn, -28.0);
	for (const double Side : { -1.0, 1.0 })
	{
		Rod(P.At(0.4, Side * 0.12, 0.62), P.At(0.44, Side * 0.12, 0.0), 0.05 * Scale, Horsehide, 5);
		Rod(P.At(-0.4, Side * 0.12, 0.62), P.At(-0.46, Side * 0.12, 0.0), 0.05 * Scale, Horsehide, 5);
	}
	Rod(P.At(-0.55, 0.0, 0.85), P.At(-0.78, 0.0, 0.5), 0.045 * Scale, Rubber, 5);
	// The rider.
	Pillar(P.At(-0.02, 0.0, 0.98), 0.16 * Scale, 0.13 * Scale, 0.42 * Scale, Cloth, 8);
	Ball(P.At(-0.02, 0.0, 1.48), FVector(0.19, 0.19, 0.21) * Scale, Skin, 5, 8);
	Ball(P.At(-0.02, 0.0, 1.54), FVector(0.27, 0.27, 0.15) * Scale, Dark, 4, 8);
	for (const double Side : { -1.0, 1.0 })
	{
		Rod(P.At(0.02, Side * 0.2, 1.02), P.At(0.08, Side * 0.24, 0.6), 0.05 * Scale, Dark, 5);
	}
	Rod(P.At(0.2, 0.18, 1.0), P.At(0.05, 0.18, 1.85), 0.018 * Scale, Gunmetal, 5); // a lance
}

void FMiniatureMesh::Wagon(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn)
{
	const FPlacing P(Where, Scale, Turn);
	const FLinearColor Timber = FLinearColor(FColor::FromHex(TEXT("6E5436")));
	const FLinearColor Cloth = Moulded(Nation, 0.8f);
	// The cart: its bed, the canvas tilt over the load, four spoked wheels (as discs) and the shafts.
	Box(P.At(-0.5, 0.0, 0.5), FVector(1.3, 0.74, 0.3) * Scale, Timber, Turn);
	Rod(P.At(-1.1, 0.0, 0.74), P.At(0.08, 0.0, 0.74), 0.34 * Scale, Canvas, 9);
	for (const double Side : { -1.0, 1.0 })
	{
		for (const double Along : { -0.95, -0.05 })
		{
			Rod(P.At(Along, Side * 0.4, 0.27), P.At(Along, Side * 0.47, 0.27), 0.27 * Scale, Rubber, 10);
		}
		Rod(P.At(0.12, Side * 0.24, 0.5), P.At(0.95, Side * 0.24, 0.66), 0.03 * Scale, Timber, 5);
	}
	// The driver on the box.
	Pillar(P.At(0.05, 0.0, 0.62), 0.13 * Scale, 0.11 * Scale, 0.34 * Scale, Cloth, 8);
	Ball(P.At(0.05, 0.0, 1.03), FVector(0.16, 0.16, 0.18) * Scale, Skin, 5, 8);
	// The horse in the shafts: barrel, neck, head, four legs, tail (the horseman's horse, a little smaller).
	const double H = 0.88;
	Ball(P.At(1.18, 0.0, 0.7), FVector(1.0, 0.38, 0.44) * Scale, Horsehide, 6, 10);
	Rod(P.At(1.18 + 0.4 * H, 0.0, 0.79), P.At(1.18 + 0.64 * H, 0.0, 1.14), 0.12 * Scale, Horsehide, 7);
	Box(P.At(1.18 + 0.76 * H, 0.0, 1.16), FVector(0.32, 0.15, 0.16) * Scale, Horsehide, Turn, -28.0);
	for (const double Side : { -1.0, 1.0 })
	{
		Rod(P.At(1.18 + 0.35 * H, Side * 0.11, 0.56), P.At(1.18 + 0.39 * H, Side * 0.11, 0.0), 0.045 * Scale, Horsehide, 5);
		Rod(P.At(1.18 - 0.35 * H, Side * 0.11, 0.56), P.At(1.18 - 0.4 * H, Side * 0.11, 0.0), 0.045 * Scale, Horsehide, 5);
	}
	Rod(P.At(1.18 - 0.48 * H, 0.0, 0.76), P.At(1.18 - 0.68 * H, 0.0, 0.44), 0.04 * Scale, Rubber, 5);
}

void FMiniatureMesh::SupplyDump(const FVector& Where, double Scale, const FLinearColor& Nation, int32 Full, bool bFilling, double Turn)
{
	const FPlacing P(Where, Scale, Turn);
	const FLinearColor Timber = FLinearColor(FColor::FromHex(TEXT("7A6040")));
	const FLinearColor Olive = FLinearColor(FColor::FromHex(TEXT("4E5236")));
	const FLinearColor Band = Moulded(Nation, 0.7f);
	// The trodden ground it stands on.
	Box(P.At(0.0, 0.0, 0.01), FVector(3.4, 2.5, 0.02) * Scale, FLinearColor(FColor::FromHex(TEXT("4A3E2C"))), Turn);
	// Crates: three stacks, each as high as the dump is full (one to three), a band of the nation's colour on each.
	const int32 High = bFilling ? 1 : FMath::Clamp(Full, 1, 3);
	const int32 Stacks = bFilling ? 1 : 3;
	for (int32 Pile = 0; Pile < Stacks; ++Pile)
	{
		const double X = -1.0 + Pile * 1.0, Y = -0.45 + (Pile % 2) * 0.2;
		for (int32 Level = 0; Level < High; ++Level)
		{
			const double Z = 0.04 + Level * 0.42;
			Box(P.At(X, Y, Z + 0.2), FVector(0.78, 0.7, 0.4) * Scale, Timber, Turn + (Level % 2) * 4.0);
			Box(P.At(X, Y, Z + 0.2), FVector(0.8, 0.72, 0.08) * Scale, Band, Turn + (Level % 2) * 4.0);
		}
	}
	if (bFilling)
	{
		// A bare pallet waiting for the column.
		Box(P.At(0.4, -0.35, 0.07), FVector(1.4, 0.9, 0.1) * Scale, Timber, Turn);
		return;
	}
	// A tarpaulin over the middle stack.
	Box(P.At(0.0, -0.25, 0.04 + High * 0.42 + 0.03), FVector(0.95, 0.85, 0.06) * Scale, Canvas, Turn, 6.0);
	// Fuel drums in a row behind.
	for (int32 Drum = 0; Drum < 5; ++Drum)
	{
		Pillar(P.At(-1.1 + Drum * 0.48, 0.78, 0.04), 0.17 * Scale, 0.17 * Scale, 0.46 * Scale, Drum % 3 == 1 ? Gunmetal : Olive, 10);
	}
}

void FMiniatureMesh::Bunker(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn)
{
	const FPlacing P(Where, Scale, Turn);
	// A low concrete casemate with a firing slit, earth banked against it, and a gun looking out.
	Pillar(P.At(0.0, 0.0, 0.0), 1.05 * Scale, 0.8 * Scale, 0.2 * Scale, FLinearColor(FColor::FromHex(TEXT("6F7450"))), 12);
	Pillar(P.At(0.0, 0.0, 0.16), 0.74 * Scale, 0.62 * Scale, 0.46 * Scale, Concrete, 12);
	Pillar(P.At(0.0, 0.0, 0.62), 0.62 * Scale, 0.4 * Scale, 0.12 * Scale, Concrete, 12);
	Box(P.At(0.68, 0.0, 0.44), FVector(0.1, 0.56, 0.11) * Scale, Rubber, Turn);
	Rod(P.At(0.6, 0.0, 0.44), P.At(1.25, 0.0, 0.47), 0.04 * Scale, Gunmetal, 6);
	Box(P.At(-0.2, 0.0, 0.78), FVector(0.2, 0.2, 0.1) * Scale, Moulded(Nation, 0.8f), Turn);
}

void FMiniatureMesh::FieldGun(const FVector& Where, double Scale, const FLinearColor& Nation, double Turn)
{
	const FPlacing P(Where, Scale, Turn);
	const FLinearColor Paint = Moulded(Nation, 0.74f);
	// Two wheels on an axle, a split trail behind, a shield, and the barrel looking over it.
	for (const double Side : { -1.0, 1.0 })
	{
		Rod(P.At(0.0, Side * 0.42, 0.3), P.At(0.0, Side * 0.52, 0.3), 0.3 * Scale, Rubber, 10);
		Rod(P.At(-0.1, Side * 0.12, 0.3), P.At(-1.25, Side * 0.38, 0.06), 0.05 * Scale, Paint, 6);
	}
	Rod(P.At(0.0, -0.42, 0.3), P.At(0.0, 0.42, 0.3), 0.06 * Scale, Gunmetal, 6);
	Box(P.At(0.12, 0.0, 0.52), FVector(0.06, 0.8, 0.5) * Scale, Paint, Turn, 8.0);
	Rod(P.At(-0.35, 0.0, 0.5), P.At(1.35, 0.0, 0.66), 0.055 * Scale, Gunmetal, 7);
	Rod(P.At(-0.3, 0.0, 0.5), P.At(0.2, 0.0, 0.55), 0.1 * Scale, Paint, 7);
}

void FMiniatureMesh::Crag(const FVector& Where, double Scale)
{
	// A rock with snow on it: what mountain troops stand beside.
	Pillar(Where, 0.55 * Scale, 0.16 * Scale, 0.95 * Scale, Stone, 7);
	Pillar(Where + FVector(0.0, 0.0, 0.62 * Scale), 0.3 * Scale, 0.0, 0.5 * Scale, SnowCap, 7);
	Pillar(Where + FVector(0.32, -0.25, 0.0) * Scale, 0.36 * Scale, 0.1 * Scale, 0.55 * Scale, Stone, 6);
}

FLinearColor FMiniatureMesh::UniformColour(const FString& Tag)
{
	// (Rulings 78 and 79: the cloth is the one the art director's table gives the country: seven cloths shared out so
	// that no two neighbours match, where there was one khaki for twenty-seven. The list below is what the game had,
	// and stands only where the table cannot be read.)
	FLinearColor Given;
	if (UnitTable::Cloth(Tag, Given))
	{
		return Given;
	}
	static const TMap<FString, const TCHAR*> Cloth = {
		{ TEXT("GER"), TEXT("5F665C") }, // field grey
		{ TEXT("USA"), TEXT("78724C") }, // olive cloth (120, 114, 76)
		{ TEXT("UK"), TEXT("8B7B52") }, // khaki serge
		{ TEXT("CAN"), TEXT("8B7B52") }, { TEXT("AUS"), TEXT("8B7B52") }, { TEXT("NZL"), TEXT("8B7B52") }, { TEXT("SAF"), TEXT("8B7B52") }, { TEXT("IND"), TEXT("8B7B52") },
		{ TEXT("SOV"), TEXT("7B7748") }, // khaki-green
		{ TEXT("JAP"), TEXT("A08856") }, { TEXT("JPN"), TEXT("A08856") }, // khaki cloth (160, 136, 86)
		{ TEXT("FRA"), TEXT("7A7250") }, { TEXT("VIC"), TEXT("7A7250") }, { TEXT("FFR"), TEXT("7A7250") }, // the khaki of 1940
		{ TEXT("ITA"), TEXT("73806C") }, // grey-green
		{ TEXT("POL"), TEXT("7C7450") }, { TEXT("BEL"), TEXT("857A56") }, { TEXT("NED"), TEXT("6E7B6A") }, // Dutch field grey-green
		{ TEXT("FIN"), TEXT("767B76") }, { TEXT("SWE"), TEXT("767C78") }, { TEXT("NOR"), TEXT("70786E") }, { TEXT("DEN"), TEXT("7E7A5C") },
		{ TEXT("HUN"), TEXT("7C7650") }, { TEXT("ROM"), TEXT("7E7852") }, { TEXT("BUL"), TEXT("7A6E52") }, { TEXT("YUG"), TEXT("77775A") },
		{ TEXT("GRE"), TEXT("7E7A52") }, { TEXT("TUR"), TEXT("7E7654") }, { TEXT("ESP"), TEXT("7E7850") }, { TEXT("POR"), TEXT("76786A") },
		{ TEXT("SUI"), TEXT("6C746C") }, { TEXT("SVK"), TEXT("7A7452") }, { TEXT("CHN"), TEXT("7F8A96") }, // the blue-grey of the Chinese armies
	};
	const TCHAR* const* Found = Cloth.Find(Tag);
	return FLinearColor(FColor::FromHex(Found ? *Found : TEXT("807A56")));
}

FLinearColor FMiniatureMesh::VehicleColour(const FString& Tag)
{
	// (and so the paint of its vehicles and its aircraft: six paints, where there was one olive for forty-three)
	FLinearColor Given;
	if (UnitTable::Paint(Tag, Given))
	{
		return Given;
	}
	static const TMap<FString, const TCHAR*> Paint = {
		{ TEXT("GER"), TEXT("4E5459") }, // tank grey
		{ TEXT("USA"), TEXT("565C3A") }, // olive drab (the art director's sheet: 86, 92, 58)
		{ TEXT("UK"), TEXT("65704E") }, { TEXT("CAN"), TEXT("65704E") }, { TEXT("AUS"), TEXT("65704E") }, { TEXT("IND"), TEXT("65704E") },
		{ TEXT("SOV"), TEXT("4F5E3E") }, // protective green
		{ TEXT("JAP"), TEXT("988256") }, { TEXT("JPN"), TEXT("988256") }, // khaki (152, 130, 86)
		{ TEXT("FRA"), TEXT("5E6A48") }, { TEXT("VIC"), TEXT("5E6A48") },
		{ TEXT("ITA"), TEXT("8A7F5E") }, // sand
		{ TEXT("POL"), TEXT("66684A") },
	};
	const TCHAR* const* Found = Paint.Find(Tag);
	return FLinearColor(FColor::FromHex(Found ? *Found : TEXT("60664A")));
}

void FMiniatureMesh::Force(const TArray<FString>& Kinds, double BaseRadius, double Top, double /*Unit*/, const FLinearColor& /*NationColour*/, const FString& Tag)
{
	// Everything on the base is to one scale, the scale of the real things: a tank is as long beside a man as a
	// real tank is. The base is taken to be a little over seven metres across: room for one tank, or a dozen men in ranks. The figures wear what the
	// nation's soldiers wore and its vehicles their wartime paint; the base under them keeps the nation's colour
	// on the map, so the two together say whose they are.
	const double Metre = BaseRadius / 3.7;
	const FLinearColor Nation = UniformColour(Tag) * 1.25f;
	const FLinearColor Vehicles = VehicleColour(Tag) * 1.3f;
	int32 Armour = 0, Guns = 0, Motor = 0, Horse = 0, Mountain = 0, Fort = 0, Foot = 0, Sappers = 0;
	bool bHeavyTanks = false; // a heavy tank corps is among them
	for (const FString& Kind : Kinds)
	{
		if (Kind == TEXT("arm")) ++Armour;
		else if (Kind == TEXT("heavy")) { ++Armour; bHeavyTanks = true; }
		else if (Kind == TEXT("art")) ++Guns;
		else if (Kind == TEXT("mot")) ++Motor;
		else if (Kind == TEXT("cav")) ++Horse;
		else if (Kind == TEXT("mtn")) ++Mountain;
		else if (Kind == TEXT("fort")) ++Fort;
		else if (Kind == TEXT("eng")) ++Sappers;
		else ++Foot;
	}
	// A place on the base, in metres from its middle: so far toward the back, so far to the right as it is looked at.
	auto On = [Top, Metre](double Back, double Right) { return FVector(Back * Metre, Right * Metre, Top); };

	// One big thing takes the middle of the base: a tank before a gun before a lorry before a bunker.
	int32 Heavy = INDEX_NONE; // 0 tank, 1 gun, 2 lorry, 3 bunker
	if (Armour > 0) Heavy = 0;
	// (Rulings 108 and 109; the art director's brief.) An army's guns stand in a line behind its base, so a gun no
	// longer takes the middle of a base that has other troops: only an army that is nothing but artillery keeps it.
	else if (Guns > 0 && Motor + Horse + Mountain + Fort + Foot + Sappers == 0) Heavy = 1;
	else if (Motor > 0) Heavy = 2;
	else if (Fort > 0) Heavy = 3;
	else if (Sappers > 0 && Foot + Mountain + Horse == 0) Heavy = 4; // engineers alone stand by their bridging gear
	const bool bHeavy = Heavy != INDEX_NONE;
	if (bHeavy)
	{
		// Turned to be seen three-quarters on.
		const FVector Where = On(-0.2, 0.45);
		const double Turn = -24.0;
		const FString HeavyModel = bHeavyTanks ? HeavyTankOf(Tag) : FString();
		switch (Heavy)
		{
		case 0:
			// The nation's own tank if there is a model of it, or a plain one of the same size in the nation's paint.
			// (a heavy tank corps of a nation that has a heavy tank modelled shows that one)
			// (while the trial tank is being judged, it stands in for the nation's own on every armoured base)
			if (bTrialTank && Sculpted(TEXT("TrialTank"), Tag, Where, Metre, Turn))
			{
				break;
			}
			if (!(!HeavyModel.IsEmpty() && Vehicle(HeavyModel, Where, Metre, Turn, false)) && !MainTank(Where, Metre, Tag, Turn, false))
			{
				Tank(Where, Metre * 2.3, Vehicles, Turn);
			}
			break;
		case 1:
			if (!Vehicle(MainGunOf(Tag), Where, Metre, Turn, false))
			{
				FieldGun(Where, Metre * 2.0, Vehicles, Turn);
			}
			break;
		case 2:
			if (!Vehicle(MainCarrierOf(Tag), Where, Metre, Turn, false))
			{
				Lorry(Where, Metre * 2.4, Vehicles, Turn);
			}
			break;
		case 3: Bunker(Where, Metre * 2.0, Nation, Turn); break;
		default:
			// The engineers' bridging gear: a pontoon on its side timbers, and a stack of decking beside it.
			Ball(Where + FVector(0.0, 0.0, 0.55 * Metre), FVector(5.6, 1.7, 0.9) * Metre, FLinearColor(FColor::FromHex(TEXT("6A7068"))), 5, 12);
			Box(Where + FVector(0.0, 0.0, 0.1 * Metre), FVector(1.2, 1.9, 0.2) * Metre, FLinearColor(FColor::FromHex(TEXT("7A5C3A"))), Turn);
			Box(Where + FVector(1.9 * Metre, 0.9 * Metre, 0.25 * Metre), FVector(2.6, 0.9, 0.5) * Metre, FLinearColor(FColor::FromHex(TEXT("8A6A44"))), Turn + 8.0);
			break;
		}
	}

	// The men fill what room is left. With nothing big on the base they stand in three ranks of four;
	// otherwise a few stand about it.
	TArray<FVector2D> Places;
	// (Art fix 12: five figures to a base, as a wargamer mounts them, each a little over life size beside the
	// vehicles so that it reads from working height: three to the fore and two behind.)
	const double FigureSize = bHeavy || bOldPieces ? 1.0 : 1.38;
	if (!bHeavy && bOldPieces)
	{
		for (int32 Rank = 0; Rank < 3; ++Rank)
		{
			for (int32 File = 0; File < 4; ++File)
			{
				Places.Add(FVector2D(-1.7 + Rank * 1.35, (File - 1.5) * 1.2 + (Rank % 2 ? 0.25 : 0.0)));
			}
		}
	}
	else if (!bHeavy)
	{
		Places = { { -1.55, -2.1 }, { -1.75, 0.0 }, { -1.55, 2.1 }, { 0.95, -1.1 }, { 0.95, 1.1 } };
	}
	else if (Heavy == 0 || Heavy == 2)
	{
		Places = { { -2.3, -2.3 }, { -0.9, -3.1 }, { 2.9, 1.6 }, { 3.2, 0.3 } };
	}
	else
	{
		Places = { { 1.6, -1.2 }, { 1.9, 1.4 }, { -2.3, -2.3 }, { 2.9, 0.2 }, { -0.9, -3.1 } };
	}
	int32 Slot = 0;
	if (Mountain > 0)
	{
		// Mountain troops stand by a rock, at the back.
		Crag(On(2.3, 2.3), Metre * 1.6);
	}
	if (Horse > 0 && !bHeavy)
	{
		// Cavalry: troopers on their horses in the front, three for one corps and five for more; any foot stand behind.
		const TArray<FVector2D> Mounts = { { -1.5, -2.0 }, { -1.5, 0.0 }, { -1.5, 2.0 }, { 1.0, -1.0 }, { 1.0, 1.0 } };
		const int32 Riders = Horse > 1 || Foot + Mountain == 0 ? 5 : 3;
		for (int32 K = 0; K < Riders; ++K)
		{
			Rider(Tag, On(Mounts[K].X, Mounts[K].Y), Metre, ((K * 7) % 5 - 2) * 4.0, false);
		}
		Places = Riders == 5 ? TArray<FVector2D>{ { 2.9, -1.8 }, { 2.9, -0.6 }, { 2.9, 0.6 }, { 2.9, 1.8 } } : TArray<FVector2D>{ { 0.8, -1.8 }, { 0.8, -0.6 }, { 0.8, 0.6 }, { 0.8, 1.8 }, { 2.2, -1.2 }, { 2.2, 0.0 }, { 2.2, 1.2 } };
	}
	// Riflemen for the corps on foot: two ranks for one corps, all three for more. A tank or a gun has a few
	// men about it whatever else the army holds.
	int32 Men = FMath::Min(bHeavy ? 2 + 2 * (Foot + Mountain) : (bOldPieces ? 4 + 4 * (Foot + Mountain) : 5), Places.Num() - Slot);
	if (!bHeavy && Foot + Mountain == 0 && Horse > 0)
	{
		Men = 0; // cavalry alone
	}
	if (Heavy == 4)
	{
		Men = FMath::Min(Places.Num() - Slot, 5); // the engineers themselves
	}
	for (int32 K = 0; K < Men && Places.IsValidIndex(Slot); ++K, ++Slot)
	{
		if (Heavy == 4)
		{
			Pioneer(Tag, On(Places[Slot].X, Places[Slot].Y), Metre * FigureSize, ((K * 7) % 5 - 2) * 5.0, false);
		}
		else
		{
			Soldier(Tag, On(Places[Slot].X, Places[Slot].Y), Metre * FigureSize, ((K * 7) % 5 - 2) * 5.0, false);
		}
	}
}
