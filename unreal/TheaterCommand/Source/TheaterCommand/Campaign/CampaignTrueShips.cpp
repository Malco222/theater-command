#include "Campaign/CampaignMiniatures.h"

#include <string>
#include <vector>

#include "Battle/CardShip.h"
#include "Battle/ShipPaintCore.h"
#include "Campaign/CampaignUnitTable.h"
#include "Campaign/MapArmies.h"
#include "Campaign/MapShips.h"
#include "Campaign/TheaterSpeed.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TheaterCommand.h"

/*
 * (Release 2, the row trueships: tc.Map.TrueShips; Brian, 24 December 2026, of all the game's graphics: "Make it look great",
 * "Make this the new go forward standard on all graphics".) The fleets of the campaign map in the sea battles' own ships, in place
 * of the ones built in code, which have one shape of hull and a few boxes for each class.
 *
 * What a ship is here:
 *   her file's plain form (nine to twelve thousand triangles for a battleship, two for a submarine), her navy's own file where it
 *     has one, else the plain ship of her class in her navy's own greys, as the map has always told navies apart;
 *   what lies deeper than the old ships' keels left out, since the sea hides it;
 *   her decks weathered and in her navy's own tone, and every corner of her shaded (Campaign/MapShips.h);
 *   a carrier's aircraft ranged aft, where the unit cards have them, from models of a few hundred triangles each.
 * She stands where the old one stood, to the same scale, and rides, smokes and leaves her wake by the same code: her funnels come
 * from her file's sockets, and her length and beam are those at the waterline.
 *
 * Her file is read on a thread of its own as the war is laid (ACampaignMapActor::AskTrueShips); the old ship stands until then, and
 * the piece is made again once (ACampaignMapActor::DressFleets). tc.Map.TrueShips 0, or -TheaterTrueShips=0: the old ones.
 */
namespace TrueShips
{
	TAutoConsoleVariable<int32> CVarTrueShips(
		TEXT("tc.Map.TrueShips"), 0,
		TEXT("1: the campaign map's fleets are the sea battles' own ships. 0: the plain ones built in code. Seen at once; also -TheaterTrueShips, -TheaterTrueShips=0."));

	constexpr double Keel = 3.5; // metres under the water: as deep as the old ships go, for a ship that heels and rides
	constexpr double DeckCell = 0.34; // (the size of the smallest part an aircraft on her deck keeps, metres: a dot of the screen from the map's lowest height)
	constexpr int32 AircraftMost = 8;
	constexpr int32 KeptMost = 160;
	const FLinearColor PlainGrey(FColor(0x7A, 0x84, 0x8C)); // (the hull and the upper works of the plain files: Tools/true_ships holds them to it)

	/** Her file under Content/Models/Ships, her navy's own or the plain one; empty for none. Of: the navy that the file is painted for, empty for the plain one. */
	FString FileOf(const FString& Kind, const FString& Tag, FString* Of = nullptr)
	{
		static TMap<FString, FString> Found;
		const FString Asked = Kind + TEXT(":") + Tag;
		const FString* Known = Found.Find(Asked);
		if (!Known)
		{
			FString Out;
			for (const std::string& Each : CardShip::FilesOf(TCHAR_TO_UTF8(*Kind), TCHAR_TO_UTF8(*Tag)))
			{
				const FString Name(UTF8_TO_TCHAR(Each.c_str()));
				if (Out.IsEmpty() && FMiniatureMesh::HasFile(TEXT("Ships/") + Name))
				{
					Out = Name;
				}
			}
			Known = &Found.Add(Asked, Out);
		}
		if (Of)
		{
			Of->Reset();
			Known->Split(TEXT("_"), nullptr, Of);
		}
		return *Known;
	}

	FString PlaneOf(const FString& Kind, const FString& Tag)
	{
		return Kind == TEXT("Carrier") ? FString(UTF8_TO_TCHAR(CardShip::DeckPlane(TCHAR_TO_UTF8(*Tag), FMiniatureMesh::YearOf(Tag, 1)).c_str())) : FString();
	}

	/**
	 * A navy's wooden decks after a year or two at sea. The files' planks are fresh from the yard, and from the map's heights a
	 * fleet of them is a row of bright cream strips. America's were stained a dark grey blue, flight decks and all; the others'
	 * wood goes grey and brown under salt, sun and boots.
	 */
	FLinearColor PlanksOf(const FString& Tag)
	{
		const TCHAR* Tone = Tag == TEXT("USA") ? TEXT("56616B") : Tag == TEXT("JAP") || Tag == TEXT("JPN") ? TEXT("736751") : Tag == TEXT("GER") ? TEXT("6C6252")
			: Tag == TEXT("ITA") ? TEXT("6F6656") : Tag == TEXT("SOV") ? TEXT("615B50") : TEXT("645D50");
		return FLinearColor(FColor::FromHex(Tone));
	}
	const FLinearColor SteelDeck(FColor(0x45, 0x4A, 0x4E));

	/** Her corners shaded and her decks worn: Campaign/MapShips.h. */
	void Shaded(FMiniatureMesh& Ship)
	{
		TheaterMapShips::FShape Shape;
		const int32 Points = Ship.Vertices.Num();
		Shape.Points.reserve(static_cast<size_t>(Points) * 5 / 4);
		Shape.Facings.reserve(static_cast<size_t>(Points) * 5 / 4);
		Shape.Paints.reserve(static_cast<size_t>(Points) * 5 / 4);
		for (int32 K = 0; K < Points; ++K)
		{
			const FColor& Paint = Ship.Colors[K];
			Shape.Points.push_back({ Ship.Vertices[K].X, Ship.Vertices[K].Y, Ship.Vertices[K].Z });
			Shape.Facings.push_back({ Ship.Normals[K].X, Ship.Normals[K].Y, Ship.Normals[K].Z });
			Shape.Paints.push_back({ Paint.R, Paint.G, Paint.B, Paint.A });
		}
		Shape.Triangles.assign(Ship.Triangles.GetData(), Ship.Triangles.GetData() + Ship.Triangles.Num());
		TheaterMapShips::Shade(Shape);
		Ship.Vertices.Reset();
		Ship.Normals.Reset();
		Ship.Colors.Reset();
		Ship.Triangles.Reset();
		for (size_t K = 0; K < Shape.Points.size(); ++K)
		{
			Ship.Vertices.Add(FVector(Shape.Points[K][0], Shape.Points[K][1], Shape.Points[K][2]));
			Ship.Normals.Add(FVector(Shape.Facings[K][0], Shape.Facings[K][1], Shape.Facings[K][2]).GetSafeNormal());
			Ship.Colors.Add(FColor(Shape.Paints[K][0], Shape.Paints[K][1], Shape.Paints[K][2], Shape.Paints[K][3]));
		}
		Ship.Triangles.Append(Shape.Triangles.data(), static_cast<int32>(Shape.Triangles.size()));
	}

	/** What one navy's greys are of another's: what the file's paint is multiplied by. */
	FLinearColor Over(const FLinearColor& Hers, const FLinearColor& Files)
	{
		return FLinearColor(Hers.R / FMath::Max(Files.R, 0.001f), Hers.G / FMath::Max(Files.G, 0.001f), Hers.B / FMath::Max(Files.B, 0.001f), 1.0f);
	}

	/** An aircraft for a carrier's deck, on a cross of two struts in place of its legs, metres, its middle where Park says one stands. */
	void DeckAircraft(const FString& Name, FMiniatureMesh& Out)
	{
		FMiniatureMesh Whole;
		if (!Whole.Vehicle(Name, FVector::ZeroVector, 1.0, 0.0, false))
		{
			return;
		}
		std::vector<double> Points, Facings;
		std::vector<uint8_t> Paints;
		for (int32 K = 0; K < Whole.Vertices.Num(); ++K)
		{
			const FVector& Point = Whole.Vertices[K];
			const FVector& Facing = Whole.Normals[K];
			const FColor& Paint = Whole.Colors[K];
			Points.insert(Points.end(), { Point.X, Point.Y, Point.Z });
			Facings.insert(Facings.end(), { Facing.X, Facing.Y, Facing.Z });
			Paints.insert(Paints.end(), { Paint.R, Paint.G, Paint.B, Paint.A });
		}
		const std::vector<int32_t> Triangles(Whole.Triangles.GetData(), Whole.Triangles.GetData() + Whole.Triangles.Num());
		const TheaterMapArmies::FFew Few = TheaterMapArmies::Thin(Points, Facings, Paints, Triangles, DeckCell);
		for (size_t K = 0; K < Few.Num(); ++K)
		{
			const double* Point = Few.Points.data() + K * 3;
			const double* Facing = Few.Facings.data() + K * 3;
			const uint8_t* Paint = Few.Paints.data() + K * 4;
			Out.Vertices.Add(FVector(Point[0], Point[1], Point[2]));
			Out.Normals.Add(FVector(Facing[0], Facing[1], Facing[2]));
			Out.Colors.Add(FColor(Paint[0], Paint[1], Paint[2], 255));
		}
		Out.Triangles.Append(Few.Triangles.data(), static_cast<int32>(Few.Triangles.size()));
		const FLinearColor Leg(FColor(0x2B, 0x2A, 0x28));
		for (const double Side : { -1.2, 1.2 })
		{
			Out.Box(FVector(-0.8, Side, 0.7 - CardShip::Stands), FVector(0.6, 0.25, 1.4), Leg);
		}
	}

	/** Her funnels' tops and her length at the waterline, from the list of places beside her file (Tools/battle_ships_in.py). */
	void Places(const FString& File, FMiniatureMesh::FTrueShip& Out)
	{
		const FString Models = FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Ships");
		const FString Alone = Models / (File + TEXT(".sockets.json"));
		FString Text;
		TSharedPtr<FJsonObject> Json;
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (!FFileHelper::LoadFileToString(Text, *Alone) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) || !Json.IsValid() || !Json->TryGetArrayField(TEXT("sockets"), List))
		{
			UE_LOG(LogTheater, Warning, TEXT("Map ships: %s has no list of places: no smoke from her funnels"), *File);
			return;
		}
		double Bow = 0.0, Stern = 0.0;
		for (const TSharedPtr<FJsonValue>& Value : *List)
		{
			const TSharedPtr<FJsonObject> Place = Value.IsValid() ? Value->AsObject() : nullptr;
			const TArray<TSharedPtr<FJsonValue>>* At = nullptr;
			FString Name;
			if (!Place.IsValid() || !Place->TryGetStringField(TEXT("name"), Name) || !Place->TryGetArrayField(TEXT("at"), At) || At->Num() < 3)
			{
				continue;
			}
			// (the file has x forward and y to the right; here her bows are toward -X and her right hand at -Y)
			if (Name.StartsWith(TEXT("funnel.")))
			{
				Out.Model.FunnelTops.Add(FVector(-(*At)[0]->AsNumber(), -(*At)[1]->AsNumber(), (*At)[2]->AsNumber()));
			}
			else if (Name.StartsWith(TEXT("muzzle.turret.")))
			{
				const TArray<TSharedPtr<FJsonValue>>* Faces = nullptr;
				TArray<FString> Said;
				Name.ParseIntoArray(Said, TEXT("."));
				FMiniatureMesh::FTrueShip::FMuzzle& Muzzle = Out.Muzzles.AddDefaulted_GetRef();
				Muzzle.At = FVector(-(*At)[0]->AsNumber(), -(*At)[1]->AsNumber(), (*At)[2]->AsNumber());
				Muzzle.Turret = Said.IsValidIndex(2) ? Said[2] : FString();
				Muzzle.bAft = Place->TryGetArrayField(TEXT("facing"), Faces) && Faces->Num() > 0 && (*Faces)[0]->AsNumber() < 0.0;
			}
			else if (Name == TEXT("wake.bow"))
			{
				Bow = (*At)[0]->AsNumber();
			}
			else if (Name == TEXT("wake.stern"))
			{
				Stern = (*At)[0]->AsNumber();
			}
		}
		Out.Long = Bow - Stern;
	}

	/** She from her file: false where it cannot be read. */
	bool Make(const FString& Kind, const FString& Tag, const FString& File, const FString& Of, const FString& Plane, FMiniatureMesh::FTrueShip& Out)
	{
		FMiniatureMesh Whole;
		{
			FLinearColor Hull, Upper, FilesHull = PlainGrey, FilesUpper = PlainGrey;
			FMiniatureMesh::NavyGreys(Tag, Hull, Upper);
			if (!Of.IsEmpty())
			{
				FMiniatureMesh::NavyGreys(Of, FilesHull, FilesUpper);
			}
			if (Kind == TEXT("Submarine"))
			{
				Upper = Hull; // (a boat has one grey: in her file too, her hull the darker for the wet)
				FilesUpper = FilesHull;
			}
			const bool bOwn = Of == Tag || (Hull.Equals(FilesHull) && Upper.Equals(FilesUpper));
			TGuardValue<bool> Coat(FMiniatureMesh::bShipCoat, true);
			TGuardValue<FLinearColor> HullBy(FMiniatureMesh::ShipHullBy, bOwn ? FLinearColor::White : Over(Hull, FilesHull));
			TGuardValue<FLinearColor> UpperBy(FMiniatureMesh::ShipUpperBy, bOwn ? FLinearColor::White : Over(Upper, FilesUpper));
			TGuardValue<FLinearColor> Planks(FMiniatureMesh::ShipPlanksAs, PlanksOf(Tag));
			TGuardValue<FLinearColor> Plating(FMiniatureMesh::ShipDeckAs, SteelDeck);
			if (!Whole.Sculpted(TEXT("Ships/") + File, Tag, FVector::ZeroVector, 1.0, 0.0, true) || Whole.Triangles.Num() == 0)
			{
				return false;
			}
		}
		// What the sea hides left out; and her beam where it meets the water.
		FMiniatureMesh& Ship = Out.Model;
		TArray<int32> Place;
		Place.Init(INDEX_NONE, Whole.Vertices.Num());
		double Port = 0.0, Starboard = 0.0;
		for (int32 T = 0; T + 2 < Whole.Triangles.Num(); T += 3)
		{
			const int32* Corner = Whole.Triangles.GetData() + T;
			if (FMath::Max3(Whole.Vertices[Corner[0]].Z, Whole.Vertices[Corner[1]].Z, Whole.Vertices[Corner[2]].Z) <= -Keel)
			{
				continue;
			}
			for (int32 K = 0; K < 3; ++K)
			{
				int32& Now = Place[Corner[K]];
				if (Now == INDEX_NONE)
				{
					const FVector& Point = Whole.Vertices[Corner[K]];
					Now = Ship.Vertices.Add(Point);
					Ship.Normals.Add(Whole.Normals[Corner[K]]);
					// (What faces the sky is marked as no painted metal, as on the ships built in code: chips and blots read as
					// scorching on a deck. Her sides are plain painted metal, wherever her file has them worn.)
					FColor Paint = Whole.Colors[Corner[K]];
					Paint.A = Paint.A == 255 || Whole.Normals[Corner[K]].Z > 0.6 ? 255 : 128;
					Ship.Colors.Add(Paint);
					if (Point.Z > -1.0 && Point.Z < 2.5)
					{
						Port = FMath::Max(Port, Point.Y);
						Starboard = FMath::Min(Starboard, Point.Y);
					}
				}
				Ship.Triangles.Add(Now);
			}
		}
		Shaded(Ship);
		Out.Faces = Ship.Triangles.Num() / 3;
		Places(File, Out);
		Out.Beam = Port - Starboard;
		if (Out.Long <= 0.0 || Out.Beam <= 0.0)
		{
			const FVector Size = FBox(Ship.Vertices).GetSize();
			Out.Long = Out.Long > 0.0 ? Out.Long : Size.X;
			Out.Beam = Out.Beam > 0.0 ? Out.Beam : Size.Y;
		}
		if (!Plane.IsEmpty())
		{
			// Her air group, on their wheels, where the unit cards have them (Battle/CardShip).
			std::vector<float> At;
			At.reserve(static_cast<size_t>(Ship.Vertices.Num()) * 3);
			for (const FVector& Point : Ship.Vertices)
			{
				At.insert(At.end(), { static_cast<float>(Point.X), static_cast<float>(Point.Y), static_cast<float>(Point.Z) });
			}
			const std::vector<uint32_t> Corners(Ship.Triangles.GetData(), Ship.Triangles.GetData() + Ship.Triangles.Num());
			FMiniatureMesh Aircraft;
			DeckAircraft(Plane + TEXT(":") + Tag, Aircraft);
			int32 Stood = 0;
			for (const CardShip::Spot& Spot : CardShip::Park(At, Corners, 1.0))
			{
				if (Stood++ < AircraftMost)
				{
					Ship.Stamp(Aircraft, FVector(Spot.X, Spot.Y, Spot.Deck + CardShip::Stands), 1.0, 0.0);
				}
			}
		}
		UE_LOG(LogTheater, Log, TEXT("Map ships: %s:%s from %s: %d points, %d triangles, %.0f m by %.1f m at the waterline, %d funnels"), *Kind, *Tag, *File, Ship.Vertices.Num(),
			Ship.Triangles.Num() / 3, Out.Long, Out.Beam, Ship.FunnelTops.Num());
		return true;
	}
}

bool FMiniatureMesh::TrueShipsWanted()
{
	static const int32 Said = []
	{
		int32 Word = -1;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterTrueShips="), Word) && FParse::Param(FCommandLine::Get(), TEXT("TheaterTrueShips")))
		{
			Word = 1;
		}
		return Word;
	}();
	return (Said >= 0 ? Said != 0 : TrueShips::CVarTrueShips.GetValueOnGameThread() != 0) && !bCodeBuilt && !bOldPieces;
}

void FMiniatureMesh::TrueShipFiles(const FString& Kind, const FString& Tag, TArray<FString>& Files)
{
	const FString File = TrueShips::FileOf(Kind, Tag), Plane = TrueShips::PlaneOf(Kind, Tag);
	if (!File.IsEmpty())
	{
		Files.AddUnique(TEXT("Ships/") + File);
	}
	if (!Plane.IsEmpty())
	{
		Files.AddUnique(Plane);
	}
}

bool FMiniatureMesh::TrueShipsRead(const TArray<FString>& Files)
{
	return TheaterSpeed::PictureRun() || !TheaterSpeed::PicturesAside() || ReadFar(Files);
}

FString FMiniatureMesh::TrueShipsSay(const TArray<const TCHAR*>& Kinds, const FString& Tag)
{
	TArray<FString> Files;
	FString Say = TEXT("|true");
	for (const TCHAR* Each : Kinds)
	{
		const FString Kind = FString(Each).LeftChop(1); // (the table of kinds has them with the colon that parts them from a nation)
		TrueShipFiles(Kind, Tag, Files);
		const FString Plane = TrueShips::PlaneOf(Kind, Tag);
		Say += Plane.IsEmpty() ? FString() : TEXT(":") + Plane; // (a navy's deck aircraft change with the years)
	}
	return Files.Num() > 0 && TrueShipsRead(Files) ? Say : FString();
}

const FMiniatureMesh::FTrueShip* FMiniatureMesh::TrueShip(const FString& Kind, const FString& Tag, bool* bOutMade)
{
	static TMap<FString, TSharedPtr<FTrueShip>> Kept;
	FString Of;
	const FString File = TrueShips::FileOf(Kind, Tag, &Of), Plane = TrueShips::PlaneOf(Kind, Tag);
	if (File.IsEmpty())
	{
		return nullptr;
	}
	// (by all that Sculpted paints a ship and an aircraft by, as FleetLook has it)
	const FString Key = FString::Printf(TEXT("%s|%s|%s|%d|%d%d"), *File, *Tag, *Plane, UnitTable::MarkEra(Tag), UnitTable::OneLook() ? 1 : 0, UnitTable::CloseMarks() ? 1 : 0)
		+ FString(UTF8_TO_TCHAR(ShipPaintCore::KeyOf(ShipPaint).c_str()));
	if (const TSharedPtr<FTrueShip>* Known = Kept.Find(Key))
	{
		return Known->Get();
	}
	if (Kept.Num() >= TrueShips::KeptMost)
	{
		Kept.Reset(); // (the years have gone by: what still sails is made again)
	}
	if (bOutMade)
	{
		*bOutMade = true;
	}
	TSharedPtr<FTrueShip> Made = MakeShared<FTrueShip>();
	if (!TrueShips::Make(Kind, Tag, File, Of, Plane, *Made))
	{
		UE_LOG(LogTheater, Warning, TEXT("Map ships: %s cannot be read: the plain ship stands"), *File);
		Made.Reset();
	}
	return Kept.Add(Key, Made).Get();
}

bool FMiniatureMesh::MakeTrueShip(const TArray<const TCHAR*>& Kinds, const FString& Tag)
{
	bool bMade = false;
	for (int32 K = 0; K < Kinds.Num() && !bMade; ++K)
	{
		TrueShip(FString(Kinds[K]).LeftChop(1), Tag, &bMade);
	}
	return bMade;
}

void FMiniatureMesh::FTrueShip::Train(double Bears, FMiniatureMesh& Out, TArray<FVector>& OutMuzzles) const
{
	Out = Model;
	OutMuzzles.Reset();
	// What hangs together in her: every piece of a turret is whole by itself, and none of them is one with the deck.
	TArray<int32> Of;
	for (int32 K = 0; K < Model.Vertices.Num(); ++K) { Of.Add(K); }
	auto Root = [&Of](int32 K)
	{
		while (Of[K] != K) { Of[K] = Of[Of[K]]; K = Of[K]; }
		return K;
	};
	for (int32 T = 0; T + 2 < Model.Triangles.Num(); T += 3)
	{
		const int32 A = Root(Model.Triangles[T]);
		for (int32 K = 1; K < 3; ++K) { Of[Root(Model.Triangles[T + K])] = A; }
	}
	TMap<int32, FBox> Pieces;
	for (int32 K = 0; K < Model.Vertices.Num(); ++K)
	{
		const int32 Piece = Root(K);
		FBox* Box = Pieces.Find(Piece);
		if (!Box) { Box = &Pieces.Add(Piece, FBox(ForceInit)); }
		*Box += Model.Vertices[K];
	}
	TArray<FString> Turrets;
	for (const FMuzzle& Muzzle : Muzzles) { Turrets.AddUnique(Muzzle.Turret); }
	// (the barrels first, by their muzzles; then the houses behind them, so that no barrel that ends over the next turret's roof is taken for a part of that)
	constexpr double Barrel = 4.7, House = 10.6, Beside = 1.95, Under = 1.45, Over = 0.55; // metres behind the muzzle, to either side, below and above
	TMap<int32, int32> TurretOf;
	for (const bool bHouses : { false, true })
	{
		for (const TPair<int32, FBox>& Piece : Pieces)
		{
			if (TurretOf.Contains(Piece.Key)) { continue; }
			for (const FMuzzle& Muzzle : Muzzles)
			{
				const double Far = Muzzle.bAft ? Muzzle.At.X - Piece.Value.Min.X : Piece.Value.Max.X - Muzzle.At.X; // (of its end that is farthest behind the muzzle, and of the nearest)
				const double Near = Muzzle.bAft ? Muzzle.At.X - Piece.Value.Max.X : Piece.Value.Min.X - Muzzle.At.X;
				const bool bHigh = Piece.Value.Min.Z > Muzzle.At.Z - Under && Piece.Value.Max.Z < Muzzle.At.Z + Over;
				const bool bBarrel = Near > -0.2 && Far < House && Piece.Value.Min.Y > Muzzle.At.Y - 0.45 && Piece.Value.Max.Y < Muzzle.At.Y + 0.45 && (Near < Barrel || Far - Near > 2.0);
				const bool bHouse = Near > Barrel && Far < House && Piece.Value.Min.Y > -Beside && Piece.Value.Max.Y < Beside;
				if (bHigh && (bHouses ? bHouse : bBarrel && Near < Barrel))
				{
					TurretOf.Add(Piece.Key, Turrets.IndexOfByKey(Muzzle.Turret));
					break;
				}
			}
		}
	}
	TArray<FVector> Pivots;
	TArray<double> Turns;
	for (int32 K = 0; K < Turrets.Num(); ++K)
	{
		FBox Whole(ForceInit);
		for (const TPair<int32, int32>& Each : TurretOf)
		{
			const FBox& Box = Pieces[Each.Key];
			if (Each.Value == K && Box.Max.Y - Box.Min.Y > 2.0)
			{
				Whole += Box.Min;
				Whole += Box.Max;
			}
		}
		const FMuzzle* First = Muzzles.FindByPredicate([&](const FMuzzle& Muzzle) { return Muzzle.Turret == Turrets[K]; });
		Pivots.Add(Whole.IsValid ? Whole.GetCenter() : First->At + FVector(First->bAft ? -7.0 : 7.0, 0.0, 0.0));
		Pivots.Last().Y = 0.0;
		Turns.Add(FMath::DegreesToRadians(FRotator::NormalizeAxis(static_cast<float>(Bears - (First->bAft ? 180.0 : 0.0)))));
	}
	// (her bows are toward -X and her right hand at -Y: what turns to the right goes from -X toward -Y)
	auto Turned = [&](const FVector& At, int32 Turret, bool bWay)
	{
		const FVector From = bWay ? FVector::ZeroVector : FVector(Pivots[Turret].X, Pivots[Turret].Y, 0.0), Off = At - From;
		const double C = FMath::Cos(Turns[Turret]), S = FMath::Sin(Turns[Turret]);
		return From + FVector(Off.X * C - Off.Y * S, Off.X * S + Off.Y * C, Off.Z);
	};
	for (int32 K = 0; K < Out.Vertices.Num(); ++K)
	{
		if (const int32* Turret = TurretOf.Find(Root(K)))
		{
			Out.Vertices[K] = Turned(Out.Vertices[K], *Turret, false);
			Out.Normals[K] = Turned(Out.Normals[K], *Turret, true);
		}
	}
	for (const FMuzzle& Muzzle : Muzzles) { OutMuzzles.Add(Turned(Muzzle.At, Turrets.IndexOfByKey(Muzzle.Turret), false)); }
}
