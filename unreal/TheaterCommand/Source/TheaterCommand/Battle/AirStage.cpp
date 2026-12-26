#include "Battle/AirStage.h"

#include "Battle/AirBreakers.h"
#include "Battle/AirCaps.h"
#include "Battle/AirShine.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShore.h"
#include "Battle/AirWakes.h"
#include "Battle/FieldPaint.h"
#include "Battle/FleetSwell.h"
#include "Battle/NavyKin.h"
#include "Battle/SeaCaps.h"
#include "Battle/SeaFace.h"
#include "Battle/SeaFlags.h"
#include "Battle/SeaFoam.h"
#include "Battle/ShipCrew.h"
#include "Battle/ShipFineMesh.h"
#include "Battle/ShipFireMouths.h"
#include "Battle/ShipEnd.h"
#include "Battle/ShipLamps.h"
#include "Battle/ShipPlateCore.h"
#include "Battle/ShipSeaCore.h"
#include "Battle/ShipTorn.h"
#include "Battle/ShipTrueSide.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Campaign/ArmyPiece.h"
#include "Campaign/CampaignEnvironment.h"
#include "Campaign/CampaignFlags.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignTextures.h"
#include "Campaign/TheaterSpeed.h" // (TheaterSpeed::PictureShare: tc.Speed.PictureSizes)
#include "Campaign/TheaterStillMesh.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Effects/ShipFireRun.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TheaterCommand.h"
#include "UnrealClient.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

/** (SetWakes, AIR-SCENE.md item 196.) The ships' ways through the water, and when and for whom their foam was last laid. */
struct FStageWakes
{
	AirWakes::Fleet Fleet;
	std::vector<AirWakes::Berth> At;
	FleetWake::Scene Scene;
	SeaFoam::Sheet Sheet;
	double LaidAt = -1.0e9;                    // the battle's time the foam was last laid for
	FVector LaidFor = FVector::ZeroVector;     // and the eye (the board's metres), and the way it looked
	FVector LaidWay = FVector::ForwardVector;
	double Sun = 1.0, Sky = 1.0;               // (LightWakes)
	int32 Told = 0;
};

namespace StageParts
{
	static double Ease(double X)
	{
		X = FMath::Clamp(X, 0.0, 1.0);
		return X * X * (3.0 - 2.0 * X);
	}

	/** The model a campaign class is drawn with (the miniature kit's names: "Battleship:USA" and so on). */
	static const TCHAR* KindOf(const FString& Class)
	{
		return Class == TEXT("bb") || Class == TEXT("ag") ? TEXT("Battleship") : Class == TEXT("cv") ? TEXT("Carrier") : Class == TEXT("dd") ? TEXT("Destroyer")
			: Class == TEXT("ss") ? TEXT("Submarine") : TEXT("Cruiser");
	}

	/** A model stretched along, across and up; the normals follow. */
	static void Stretched(FMiniatureMesh& Model, const FVector& Stretch)
	{
		for (FVector& Point : Model.Vertices)
		{
			Point *= Stretch;
		}
		for (FVector& Normal : Model.Normals)
		{
			Normal = (Normal / Stretch).GetSafeNormal();
		}
	}

	/**
	 * An American ship in the stage's paint, Measure 1 of 1941: the miniature kit's navy grey (the unit table's 5F6E80,
	 * a light blue-grey) to Dark Gray 5-D, and her wooden decks (the kit's B79E74) stained Deck Blue 20-B, as the
	 * battleships at Pearl Harbor wore them. From above, her planks were most of what showed, and Battleship Row read
	 * tan (the art director on 2b177386's Pearl 06, 22 November 04:16Z: "Measure 1 is a cool dark grey"). Each colour
	 * within a few levels of the kit's is moved by the same step, so any shading the kit laid on it stays; the map's
	 * own miniatures keep the kit's paint. Returns how many points were repainted.
	 */
	static int32 InStagePaint(FMiniatureMesh& Model, const FString& Nation)
	{
		if (Nation != TEXT("USA"))
		{
			return 0;
		}
		struct FRepaint
		{
			FColor From, To;
		};
		static const FRepaint Repaints[] = {
			{ FColor(0x5F, 0x6E, 0x80), FColor(0x4E, 0x54, 0x5A) }, // (navy grey to Dark Gray 5-D)
			{ FColor(0xB7, 0x9E, 0x74), FColor(0x3E, 0x47, 0x55) }, // (teak planks to Deck Blue 20-B)
		};
		int32 Count = 0;
		for (FColor& C : Model.Colors)
		{
			for (const FRepaint& R : Repaints)
			{
				const int32 DR = static_cast<int32>(C.R) - R.From.R, DG = static_cast<int32>(C.G) - R.From.G, DB = static_cast<int32>(C.B) - R.From.B;
				if (FMath::Abs(DR) <= 14 && FMath::Abs(DG) <= 14 && FMath::Abs(DB) <= 14)
				{
					C.R = static_cast<uint8>(FMath::Clamp(R.To.R + DR, 0, 255));
					C.G = static_cast<uint8>(FMath::Clamp(R.To.G + DG, 0, 255));
					C.B = static_cast<uint8>(FMath::Clamp(R.To.B + DB, 0, 255));
					++Count;
					break;
				}
			}
		}
		return Count;
	}

	/**
	 * The kit's model of her class stretched to her own size (AirFeed::HullOf): along her length, across her beam, and
	 * up by the beam's share, so that her upperworks keep their look; the normals follow. The kit has one model a class
	 * and navy (the American battleship an Iowa, 270 m), and Battleship Row's 1941 berths are laid for ships of 178 to
	 * 190 m: Brian on the film of build 1768 saw them on top of each other.
	 */
	static FVector FitHull(FMiniatureMesh& Model, const FStageShip& Given, double U)
	{
		if (Model.Vertices.Num() == 0)
		{
			return FVector::OneVector;
		}
		FBox Bounds(ForceInit);
		for (const FVector& Point : Model.Vertices)
		{
			Bounds += Point;
		}
		const FVector Size = Bounds.GetSize() / U;
		const AirFeed::HullSize Want = AirFeed::HullOf(std::string(TCHAR_TO_UTF8(*Given.Class)), std::string(TCHAR_TO_UTF8(*Given.Name)), std::string(TCHAR_TO_UTF8(*Given.Nation)));
		if (Size.X < 1.0 || Size.Y < 1.0 || Want.Long <= 0.0 || Want.Beam <= 0.0)
		{
			return FVector::OneVector;
		}
		const FVector Stretch(Want.Long / Size.X, Want.Beam / Size.Y, Want.Beam / Size.Y);
		Stretched(Model, Stretch);
		return Stretch;
	}

	/**
	 * The battle modeller's own model of her (tools/battle-models, the same bar as the B-17: Brian, 23 November 2026,
	 * "i want all navy graphics to be as good as the air planes bench mark"), if the game has it: Content/Models/Ships/
	 * <Kind>_<navy>.json, else <Kind>.json; empty where there is none, and the kit's code-built miniature stands in.
	 * A merchant (mv) is a freighter, a tanker or a troopship by her number, about 13, 5 and 2 in 20 as convoys sailed.
	 * "-TheaterOldShips" (or the map's "-TheaterCodeBuilt") keeps every ship code-built: to set the two side by side and to time them.
	 */
	static FString ShipFileOf(const FStageShip& Given)
	{
		static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("TheaterOldShips"));
		if (bOld || FMiniatureMesh::bCodeBuilt)
		{
			return FString();
		}
		const FString& C = Given.Class;
		FString Kind;
		if (C == TEXT("bb") || C == TEXT("bc") || C == TEXT("ag"))
		{
			Kind = TEXT("Battleship");
		}
		else if (C == TEXT("cv") || C == TEXT("cvl") || C == TEXT("cve"))
		{
			Kind = TEXT("Carrier");
		}
		else if (C == TEXT("dd") || C == TEXT("de") || C == TEXT("tb"))
		{
			Kind = TEXT("Destroyer");
		}
		else if (C == TEXT("ss"))
		{
			Kind = TEXT("Submarine");
		}
		else if (C == TEXT("mv"))
		{
			const uint32 Roll = (static_cast<uint32>(Given.Id) * 2654435761u >> 16) % 20u;
			Kind = Roll < 13u ? TEXT("Freighter") : Roll < 18u ? TEXT("Tanker") : TEXT("Troopship");
		}
		else
		{
			Kind = TEXT("Cruiser");
		}
		const FString Navy(UTF8_TO_TCHAR(NavyKin::ShipsOf(std::string(TCHAR_TO_UTF8(*Given.Nation))).c_str()));
		static TMap<FString, FString> Found;
		const FString Asked = Kind + TEXT("_") + Navy;
		if (const FString* Known = Found.Find(Asked))
		{
			return *Known;
		}
		const FString Dir = FPaths::ProjectContentDir() / TEXT("Models") / TEXT("Ships");
		const FString Out = FPaths::FileExists(Dir / (Asked + TEXT(".json"))) ? TEXT("Ships/") + Asked
			: FPaths::FileExists(Dir / (Kind + TEXT(".json"))) ? TEXT("Ships/") + Kind : FString();
		Found.Add(Asked, Out);
		return Out;
	}

	/**
	 * Whether she is fitted to a size of her own (a named ship of AirFeed::HullOf, such as Battleship Row's 1941 ships):
	 * the battle modeller's models are drawn to their own class's size, and only a named ship is stretched to hers.
	 */
	static bool NamedHull(const FStageShip& Given)
	{
		if (Given.Name.IsEmpty())
		{
			return false;
		}
		const std::string Class(TCHAR_TO_UTF8(*Given.Class)), Nation(TCHAR_TO_UTF8(*Given.Nation));
		const AirFeed::HullSize Hers = AirFeed::HullOf(Class, std::string(TCHAR_TO_UTF8(*Given.Name)), Nation), Any = AirFeed::HullOf(Class, std::string(), Nation);
		return Hers.Long != Any.Long || Hers.Beam != Any.Beam;
	}

	/**
	 * A model file's sockets (its "sockets": funnel mouths, periscope heads, gun muzzles, depth-charge racks), each at
	 * its place in the game's frame (nose toward -X, right hand at -Y, metres), read once a file.
	 */
	static const TMap<FString, FVector>& SocketsOf(const FString& File, std::vector<ShipGunPlaces::Place>* OutLightGuns = nullptr)
	{
		static TMap<FString, TMap<FString, FVector>> Read;
		static TMap<FString, std::vector<ShipGunPlaces::Place>> LightGuns; // (her "aa.1" and on, in her own metres, with the way each looks)
		if (OutLightGuns)
		{
			SocketsOf(File);
			*OutLightGuns = LightGuns.FindRef(File);
		}
		if (const TMap<FString, FVector>* Known = Read.Find(File))
		{
			return *Known;
		}
		TMap<FString, FVector>& Out = Read.Add(File);
		FString Text;
		TSharedPtr<FJsonObject> Json;
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		// (Tools/battle_ships_in.py writes them alone beside the model, <name>.sockets.json: read that where it is there)
		const FString Models = FPaths::ProjectContentDir() / TEXT("Models");
		const FString Alone = Models / (File + TEXT(".sockets.json"));
		if (FFileHelper::LoadFileToString(Text, *(FPaths::FileExists(Alone) ? Alone : Models / (File + TEXT(".json"))))
			&& FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) && Json.IsValid() && Json->TryGetArrayField(TEXT("sockets"), List))
		{
			for (const TSharedPtr<FJsonValue>& Value : *List)
			{
				const TSharedPtr<FJsonObject> Socket = Value.IsValid() ? Value->AsObject() : nullptr;
				const TArray<TSharedPtr<FJsonValue>>* At = nullptr;
				FString Name;
				if (Socket.IsValid() && Socket->TryGetStringField(TEXT("name"), Name) && Socket->TryGetArrayField(TEXT("at"), At) && At->Num() >= 3)
				{
					Out.Add(Name, FVector(-(*At)[0]->AsNumber(), -(*At)[1]->AsNumber(), (*At)[2]->AsNumber()));
					if (Name.StartsWith(TEXT("aa.")))
					{
						ShipGunPlaces::Place Gun;
						Gun.Fore = (*At)[0]->AsNumber();
						Gun.Right = (*At)[1]->AsNumber();
						Gun.Up = (*At)[2]->AsNumber();
						Gun.N = FCString::Atoi(*Name.RightChop(3));
						const TArray<TSharedPtr<FJsonValue>>* Way = nullptr;
						if (Socket->TryGetArrayField(TEXT("facing"), Way) && Way->Num() >= 2)
						{
							Gun.WayFore = (*Way)[0]->AsNumber();
							Gun.WayRight = (*Way)[1]->AsNumber();
						}
						LightGuns.FindOrAdd(File).push_back(Gun);
					}
				}
			}
		}
		return Out;
	}

	/**
	 * A model file's parts (its "parts": each one's name, pivot, axis of turning, limits and way of sliding) and which part
	 * each point of its near and far meshes belongs to (their "part", by point as Sculpted keeps the points), in the game's
	 * frame as the points are (nose toward -X, right hand at -Y, metres), read once a file: a gun's mount and barrel are
	 * cut out of her hull by them and drawn on their own, to be trained (TrainGun).
	 */
	struct FModelPart
	{
		FString Name;
		FVector Pivot = FVector::ZeroVector, Axis = FVector::UpVector, Slide = FVector::ZeroVector;
		double Least = -180.0, Most = 180.0, SlideMost = 0.0;
	};
	struct FModelParts
	{
		TArray<FModelPart> List;
		TArray<int32> Near, Far; // by point: its part's place in List
		int32 Find(const FString& Name) const
		{
			return List.IndexOfByPredicate([&Name](const FModelPart& Each) { return Each.Name == Name; });
		}
	};
	static const FModelParts& PartsOf(const FString& File)
	{
		static TMap<FString, FModelParts> Read;
		if (const FModelParts* Known = Read.Find(File))
		{
			return *Known;
		}
		FModelParts& Out = Read.Add(File);
		FString Text;
		TSharedPtr<FJsonObject> Json;
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Models") / (File + TEXT(".json"))))
			|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) || !Json.IsValid() || !Json->TryGetArrayField(TEXT("parts"), List))
		{
			return Out;
		}
		// (the file has x forward and y to the right: both turned, as the points are)
		auto Turned = [](const TArray<TSharedPtr<FJsonValue>>* Three, const FVector& Unsaid)
		{
			return Three && Three->Num() >= 3 ? FVector(-(*Three)[0]->AsNumber(), -(*Three)[1]->AsNumber(), (*Three)[2]->AsNumber()) : Unsaid;
		};
		for (const TSharedPtr<FJsonValue>& Value : *List)
		{
			FModelPart& Each = Out.List.AddDefaulted_GetRef();
			const TSharedPtr<FJsonObject> Part = Value.IsValid() ? Value->AsObject() : nullptr;
			if (!Part.IsValid())
			{
				continue;
			}
			const TArray<TSharedPtr<FJsonValue>> *Pivot = nullptr, *Axis = nullptr, *Slide = nullptr, *Limits = nullptr, *SlideLimits = nullptr;
			Part->TryGetStringField(TEXT("name"), Each.Name);
			Part->TryGetArrayField(TEXT("pivot"), Pivot);
			Part->TryGetArrayField(TEXT("axis"), Axis);
			Part->TryGetArrayField(TEXT("slide"), Slide);
			Part->TryGetArrayField(TEXT("limits"), Limits);
			Part->TryGetArrayField(TEXT("slide_limits"), SlideLimits);
			Each.Pivot = Turned(Pivot, FVector::ZeroVector);
			Each.Axis = Turned(Axis, FVector::UpVector).GetSafeNormal();
			Each.Slide = Turned(Slide, FVector::ZeroVector).GetSafeNormal();
			if (Limits && Limits->Num() >= 2)
			{
				Each.Least = (*Limits)[0]->AsNumber();
				Each.Most = (*Limits)[1]->AsNumber();
			}
			if (SlideLimits && SlideLimits->Num() >= 2)
			{
				Each.SlideMost = (*SlideLimits)[1]->AsNumber();
			}
		}
		for (const bool bFarMesh : { false, true })
		{
			const TSharedPtr<FJsonObject>* Mesh = nullptr;
			const TArray<TSharedPtr<FJsonValue>>* Of = nullptr;
			TArray<int32>& Into = bFarMesh ? Out.Far : Out.Near;
			if (Json->TryGetObjectField(bFarMesh ? TEXT("far") : TEXT("near"), Mesh) && (*Mesh)->TryGetArrayField(TEXT("part"), Of))
			{
				Into.Reserve(Of->Num());
				for (const TSharedPtr<FJsonValue>& Point : *Of)
				{
					Into.Add(static_cast<int32>(Point->AsNumber()));
				}
			}
		}
		return Out;
	}

	/**
	 * Model's triangles parted by the parts their points belong to (Of, by point; a triangle whose corners lie in more
	 * than one part stays with the hull): those of each of Cut into a mesh of its own (Out, in Cut's order), its points
	 * less that part's pivot (Pivots, units) so that it turns about it; the rest, Model's own corners, into Keep.
	 */
	static void CutParts(const FMiniatureMesh& Model, const TArray<int32>& Of, const TArray<int32>& Cut, const TArray<FVector>& Pivots, TArray<int32>& Keep, TArray<FMiniatureMesh>& Out)
	{
		Keep.Reset(Model.Triangles.Num());
		Out.Reset();
		Out.SetNum(Cut.Num());
		TArray<TMap<int32, int32>> Slots;
		Slots.SetNum(Cut.Num());
		for (int32 T = 0; T + 2 < Model.Triangles.Num(); T += 3)
		{
			const int32 A = Model.Triangles[T], B = Model.Triangles[T + 1], C = Model.Triangles[T + 2];
			const int32 Part = Of.IsValidIndex(A) && Of.IsValidIndex(B) && Of.IsValidIndex(C) && Of[A] == Of[B] && Of[A] == Of[C] ? Of[A] : INDEX_NONE;
			const int32 Which = Part == INDEX_NONE ? INDEX_NONE : Cut.IndexOfByKey(Part);
			if (Which == INDEX_NONE || !Pivots.IsValidIndex(Which))
			{
				Keep.Append({ A, B, C });
				continue;
			}
			FMiniatureMesh& Into = Out[Which];
			for (const int32 Corner : { A, B, C })
			{
				const int32* Had = Slots[Which].Find(Corner);
				const int32 Slot = Had ? *Had : Slots[Which].Add(Corner, Into.Vertices.Num());
				if (!Had)
				{
					Into.Vertices.Add(Model.Vertices[Corner] - Pivots[Which]);
					Into.Normals.Add(Model.Normals[Corner]);
					Into.Colors.Add(Model.Colors[Corner]);
				}
				Into.Triangles.Add(Slot);
			}
		}
	}

	/**
	 * Her model, near (all its detail) or far (the modeller's lighter one, for a ship well off): the battle modeller's
	 * where the game has it, else the kit's code-built miniature (near only), fitted to her size where it is to be
	 * (FitHull, NamedHull), and the stretch that took. False where there is none, or no far one.
	 */
	static bool HullModel(const FStageShip& Given, bool bFar, double U, FMiniatureMesh& Model, FString& OutFile, FVector& OutStretch,
		const ShipPaintCore::Options& Paint = ShipPaintCore::Options())
	{
		OutFile = ShipFileOf(Given);
		OutStretch = FVector::OneVector;
		{
			TGuardValue<uint8> Painted(Model.Finish, 128); // (ships are painted metal: the kit's; the modeller's say so point by point)
			TGuardValue<ShipPaintCore::Options> Painting(FMiniatureMesh::ShipPaint, Paint); // (today's unless the sea battle asked: SetShipPaint)
			if (!OutFile.IsEmpty() && !Model.Sculpted(OutFile, Given.Nation, FVector::ZeroVector, U, 0.0, bFar))
			{
				OutFile.Empty();
			}
			if (OutFile.IsEmpty() && (bFar || !Model.Vehicle(FString(KindOf(Given.Class)) + TEXT(":") + Given.Nation, FVector::ZeroVector, U, 0.0)))
			{
				return false;
			}
		}
		if (Model.Vertices.Num() == 0)
		{
			return false;
		}
		if (OutFile.IsEmpty() || NamedHull(Given))
		{
			OutStretch = FitHull(Model, Given, U);
		}
		return true;
	}

	/** Her funnels' mouths from her model's sockets ("funnel.1", "funnel.2"...), fitted as her model is; W as FindFunnels gives it. */
	static void SocketFunnels(const FString& File, const FString& Class, const FVector& Stretch, double U, TArray<FVector4>& Out)
	{
		Out.Reset();
		const double Width = Class == TEXT("dd") || Class == TEXT("de") ? 3.2 : Class == TEXT("mv") ? 5.5 : Class == TEXT("bb") ? 8.0 : Class == TEXT("cv") ? 6.0 : 5.0;
		const TMap<FString, FVector>& Sockets = SocketsOf(File);
		for (int32 N = 1; N <= 6; ++N)
		{
			const FVector* At = Sockets.Find(FString::Printf(TEXT("funnel.%d"), N));
			if (!At)
			{
				break;
			}
			const FVector Top = *At * Stretch * U;
			Out.Add(FVector4(Top.X, Top.Y, Top.Z, Width));
		}
	}

	/**
	 * Her funnels on her fitted model, for the effects kit's funnel smoke: found by their dark caps (the ship models'
	 * funnel caps, 17181A in Campaign/CampaignShips.cpp, a paint nothing else on a ship has), each funnel one cap,
	 * the cap's points joined by its own triangles and by points lying in one place. Each top: the middle of the cap
	 * at its highest point (the hull's frame, in units), and its width there (W, metres) as the kit wants it, the mean
	 * of its length and breadth: about 3 m a destroyer, 4 to 6 a cruiser, 6 to 10 a battleship.
	 */
	static void FindFunnels(const FMiniatureMesh& Model, double U, TArray<FVector4>& Out)
	{
		Out.Reset();
		static const FColor Cap = FLinearColor(FColor::FromHex(TEXT("17181A"))).ToFColor(true);
		double Highest = 0.0;
		for (const FVector& Point : Model.Vertices)
		{
			Highest = FMath::Max(Highest, Point.Z);
		}
		TMap<int32, int32> Slot; // a cap point's index in the model -> its place among the caps' points
		TArray<int32> Points;
		for (int32 K = 0; K < Model.Vertices.Num() && K < Model.Colors.Num(); ++K)
		{
			const FColor& C = Model.Colors[K];
			const bool bCap = FMath::Abs(int32(C.R) - int32(Cap.R)) <= 1 && FMath::Abs(int32(C.G) - int32(Cap.G)) <= 1 && FMath::Abs(int32(C.B) - int32(Cap.B)) <= 1;
			if (bCap && Model.Vertices[K].Z > Highest * 0.35)
			{
				Slot.Add(K, Points.Num());
				Points.Add(K);
			}
		}
		if (Points.Num() == 0)
		{
			return;
		}
		TArray<int32> Parent;
		Parent.SetNum(Points.Num());
		for (int32 K = 0; K < Parent.Num(); ++K)
		{
			Parent[K] = K;
		}
		auto Root = [&Parent](int32 K)
		{
			while (Parent[K] != K)
			{
				Parent[K] = Parent[Parent[K]];
				K = Parent[K];
			}
			return K;
		};
		auto Join = [&Parent, &Root](int32 A, int32 B) { Parent[Root(A)] = Root(B); };
		for (int32 T = 0; T + 2 < Model.Triangles.Num(); T += 3)
		{
			const int32* A = Slot.Find(Model.Triangles[T]);
			const int32* B = Slot.Find(Model.Triangles[T + 1]);
			const int32* C = Slot.Find(Model.Triangles[T + 2]);
			if (A && B) { Join(*A, *B); }
			if (B && C) { Join(*B, *C); }
			if (A && C) { Join(*A, *C); }
		}
		{
			// (points lying in one place, a face's own copies of a shared corner, are one)
			TMap<FIntVector, int32> ByPlace;
			const double Grain = 0.05 * U;
			for (int32 K = 0; K < Points.Num(); ++K)
			{
				const FVector& P = Model.Vertices[Points[K]];
				const FIntVector Place(FMath::RoundToInt(P.X / Grain), FMath::RoundToInt(P.Y / Grain), FMath::RoundToInt(P.Z / Grain));
				if (const int32* Seen = ByPlace.Find(Place))
				{
					Join(K, *Seen);
				}
				else
				{
					ByPlace.Add(Place, K);
				}
			}
		}
		TMap<int32, FBox> Caps;
		for (int32 K = 0; K < Points.Num(); ++K)
		{
			FBox& Box = Caps.FindOrAdd(Root(K), FBox(ForceInit));
			Box += Model.Vertices[Points[K]];
		}
		for (const TPair<int32, FBox>& Each : Caps)
		{
			const FVector Middle = Each.Value.GetCenter(), Size = Each.Value.GetSize() / U;
			const double Wide = FMath::Sqrt(FMath::Max(Size.X, 0.5) * FMath::Max(Size.Y, 0.5));
			Out.Add(FVector4(Middle.X, Middle.Y, Each.Value.Max.Z, FMath::Clamp(Wide, 1.0, 14.0)));
		}
		Out.Sort([](const FVector4& A, const FVector4& B) { return A.X < B.X; });
	}

	/**
	 * (The effects thread's oil fires at sea, passed by the art director 19 November 04:48Z, kit 5cd0115.) Oil burning
	 * where a ship went down, or on a burning ship's deck: one column for each ship lost, until the scene ends. Written
	 * so that it builds before the kit's OilFire reaches unreal and after: the call is made only where the kit has it.
	 * SinceSeconds: how long the fire has burned already, so the kit stands its column grown (the effects kit's 01f2dfc7).
	 */
	template <typename TKit>
	static bool OilFire(TKit* Kit, int32 Id, const FVector& WorldAt, float ReachMetres, const TCHAR* Kind, float SinceSeconds = 0.0f)
	{
		if constexpr (requires(TKit* K, int32 I, const FVector& At, float R, const FString& W, double Until, float Since) { K->OilFire(I, At, R, W, Until, Since); })
		{
			if (Kit)
			{
				Kit->OilFire(Id, WorldAt, ReachMetres, FString(Kind), 0.0, SinceSeconds);
				return true;
			}
		}
		return false;
	}

	template <typename TKit>
	static void OilStop(TKit* Kit, int32 Id)
	{
		if constexpr (requires(TKit* K, int32 I) { K->OilStop(I); })
		{
			if (Kit)
			{
				Kit->OilStop(Id);
			}
		}
	}

	/** How much a ship's oil column matters to the picture: the capital ships first, then the cruisers, then the rest. */
	static int32 OilRank(const FString& Class)
	{
		return Class == TEXT("bb") || Class == TEXT("cv") || Class == TEXT("ag") ? 3 : Class == TEXT("dd") ? 1 : 2;
	}

	static TArray<double> Numbers(const TSharedPtr<FJsonValue>& Value)
	{
		TArray<double> Out;
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (Value.IsValid() && Value->TryGetArray(List))
		{
			Out.Reserve(List->Num());
			for (const TSharedPtr<FJsonValue>& Item : *List)
			{
				Out.Add(Item.IsValid() ? Item->AsNumber() : 0.0);
			}
		}
		return Out;
	}

	static const FLinearColor TankPaint = FLinearColor(FColor::FromHex(TEXT("BDB6A2")));
	static const FLinearColor HangarPaint = FLinearColor(FColor::FromHex(TEXT("8C8A80")));
	static const FLinearColor RoofPaint = FLinearColor(FColor::FromHex(TEXT("6F6E68")));
	// The yard's (the historian's 1941 blocks): the pads, the apron and the docks' coping a weathered concrete, a
	// drained dock's floor dark, the floating dock's steel the grey of the ships beside it.
	// (about 140 luma: the art director, 17:45Z; a cool grey, 22 November: the warm 8F8B83 read tan under the morning
	// sun, "the quays should be grey, not tan", the art director on 2b177386's frames, 04:16Z; Oahu's stage paints its
	// quays the same)
	static const FLinearColor ConcretePaint = FLinearColor(FColor::FromHex(TEXT("8A8D90")));
	static const FLinearColor DockFloorPaint = FLinearColor(FColor::FromHex(TEXT("4A4844")));
	static const FLinearColor DockSteelPaint = FLinearColor(FColor::FromHex(TEXT("5C6062")));
	// (item 216: what a harbour's yard has beside a stage file's five kinds; src/battle/air/harbours.ts KIND)
	constexpr int32 Mole = 5, Crane = 6, Light = 7;
	static const FLinearColor CranePaint = FLinearColor(FColor::FromHex(TEXT("4A5350")));
	static const FLinearColor LightPaint = FLinearColor(FColor::FromHex(TEXT("C9C5B8")));
	// (its concrete old and stained: the set pieces' grey read white beside a painted town's roofs)
	static const FLinearColor QuayPaint = FLinearColor(FColor::FromHex(TEXT("6C6B66")));
	// (its oil tanks painted dull in wartime: pale ones read as white blocks from the air)
	static const FLinearColor DullTankPaint = FLinearColor(FColor::FromHex(TEXT("77745F")));
	static const FLinearColor ShedWalls[] = { FLinearColor(FColor::FromHex(TEXT("6B5347"))), FLinearColor(FColor::FromHex(TEXT("75726A"))), FLinearColor(FColor::FromHex(TEXT("5F5A50"))), FLinearColor(FColor::FromHex(TEXT("7A6F5E"))) };
	static const FLinearColor ShedRoofs[] = { FLinearColor(FColor::FromHex(TEXT("55534F"))), FLinearColor(FColor::FromHex(TEXT("64483A"))), FLinearColor(FColor::FromHex(TEXT("4C4F50"))), FLinearColor(FColor::FromHex(TEXT("5A4A40"))) };
	static constexpr double YardSkirt = -4.5; // metres under a yard block's ground its sides reach down to
	static const FLinearColor TrunkPaint = FLinearColor(FColor::FromHex(TEXT("7A6A55")));
	static const FLinearColor FrondPaint = FLinearColor(FColor::FromHex(TEXT("3F6A2E")));
	// A deep blue, 1.7 times the light of the 1C4453 it was and bluer (the art director on build 1778's Oahu 06: the
	// harbour read 34 of brightness and grey-teal looking down on the ships, the brief's near sea is 50 to 70; the
	// battle's grade takes nearly half the colour out of the darks, so the paint carries more blue than the picture
	// shows). The first run's 24505F measured 100 to 118 looking down from 5 km, against her mark of 80 or under.
	static const FColor SeaPaint = FColor::FromHex(TEXT("1F577A"));
	/**
	 * The sea's paint under the day's sun: as it is up to a sun 20 degrees high, and darker as the sun climbs, to 0.55
	 * of it at 45 degrees and over, its hue kept (the art director on build 1732: Midway's sun at 45 lit the open sea
	 * to 78 to 90 of brightness and teal, against Pearl Harbor's 42 to 47 under its morning sun; her mark there was 55
	 * to 60). At 0.55 Midway's sea keeps the light it had under the old paint at 0.65, and a little more (the material
	 * takes the paint to the power 2.2: 0.55 of the new paint is 1.17 times the light of 0.65 of the old).
	 */
	static FColor SeaPaintUnder(double SunElevationDegrees)
	{
		const double Darker = 1.0 - 0.45 * FMath::Clamp((SunElevationDegrees - 20.0) / 25.0, 0.0, 1.0);
		auto Byte = [Darker](uint8 Channel) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Channel * Darker), 0, 255)); };
		return FColor(Byte(SeaPaint.R), Byte(SeaPaint.G), Byte(SeaPaint.B));
	}
}

AAirStage::AAirStage()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // (only the stage test ticks itself: a battle's scene calls Advance)
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

void AAirStage::EndPlay(const EEndPlayReason::Type Reason)
{
	Looks.End();
	if (OwnEffects.IsValid())
	{
		OwnEffects->End();
		OwnEffects.Reset();
	}
	Effects = nullptr;
	HullWaves.Reset(); // (its sheets go before the stage they lie on)
	Crews.Reset();     // (waits for a navy's men still being read)
	FineShips.Reset(); // (waits for a mesh still being read; what is drawn keeps its own until it goes)
	Super::EndPlay(Reason);
}

// ---------------------------------------------------------------------------------------------------------------
// Where things are: stage metres, the board, this actor's frame, the world.

FVector2D AAirStage::StageToBoard(const FVector2D& Stage) const
{
	const double DX = Stage.X - StageAim.X, DY = Stage.Y - StageAim.Y, C = FMath::Cos(StageTurn), S = FMath::Sin(StageTurn);
	return FVector2D(BoardTarget.X + DX * C - DY * S, BoardTarget.Y + DX * S + DY * C);
}

FVector2D AAirStage::BoardToStage(const FVector2D& Board) const
{
	const double DX = Board.X - BoardTarget.X, DY = Board.Y - BoardTarget.Y, C = FMath::Cos(StageTurn), S = FMath::Sin(StageTurn);
	return FVector2D(StageAim.X + DX * C + DY * S, StageAim.Y - DX * S + DY * C);
}

FVector AAirStage::BoardToLocal(const FVector2D& Board, double ZMetres) const
{
	// (up the board is the actor's X, across it its Y: the world's way, X ahead and Y to the right, seen from above)
	return FVector(Board.Y, Board.X, ZMetres) * UnitsPerMetre;
}

FVector AAirStage::StageToLocal(const FVector& Stage) const
{
	return BoardToLocal(StageToBoard(FVector2D(Stage.X, Stage.Y)), Stage.Z);
}

FVector AAirStage::StageToWorld(const FVector& Stage) const
{
	return GetActorTransform().TransformPosition(StageToLocal(Stage));
}

double AAirStage::HeadingToYaw(double BoardHeading) const
{
	// A heading on the board (0 up it, clockwise) is the yaw of the same way in the actor's frame.
	return FMath::RadiansToDegrees(BoardHeading);
}

double AAirStage::StageHeight(double East, double North) const
{
	if (GridCols <= 0 || GridRows <= 0 || GridCell <= 0.0)
	{
		return 0.0;
	}
	const int32 C = FMath::FloorToInt((East - GridE0) / GridCell), R = FMath::FloorToInt((North - GridN0) / GridCell);
	if (C < 0 || R < 0 || C >= GridCols || R >= GridRows)
	{
		return 0.0;
	}
	return FMath::Max(0.0, static_cast<double>(GridZ[R * GridCols + C]));
}

double AAirStage::DockFloor(const FVector2D& Stage) const
{
	// A dry dock's basin (the yard's kind 1: drawn drained, its floor 0.2 m over the ground) or a floating dock's
	// pontoon (kind 3: 1.5 m up), as tools/stages/yard.py lays them; the cloud test finds the docked ships inside.
	for (const TArray<double>& Block : Yard)
	{
		const int32 Kind = Block.Num() >= 8 ? static_cast<int32>(Block[7]) : -1;
		if (Kind != 1 && Kind != 3)
		{
			continue;
		}
		const double Compass = FMath::DegreesToRadians(Block[6]);
		const double Dx = Stage.X - Block[0], Dy = Stage.Y - Block[1];
		const double Ahead = Dx * FMath::Sin(Compass) + Dy * FMath::Cos(Compass), Aside = Dx * FMath::Cos(Compass) - Dy * FMath::Sin(Compass);
		const double BasinLong = Kind == 1 ? Block[3] - 20.0 : Block[3], BasinWide = Kind == 1 ? Block[4] - 15.0 : Block[4] - 6.0;
		if (FMath::Abs(Ahead) <= BasinLong * 0.5 && FMath::Abs(Aside) <= BasinWide * 0.5)
		{
			return Kind == 1 ? Block[2] + 0.2 : 1.5;
		}
	}
	return 0.0;
}

double AAirStage::GroundZ(const FVector& Where) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(Where);
	const FVector2D Stage = BoardToStage(FVector2D(Local.Y, Local.X) / UnitsPerMetre);
	return GetActorTransform().TransformPosition(FVector(Local.X, Local.Y, StageHeight(Stage.X, Stage.Y) * UnitsPerMetre)).Z;
}

std::function<double(double, double)> AAirStage::GroundAside() const
{
	struct FKept
	{
		FTransform Actor;
		FVector2D Aim, Target;
		double Turn = 0.0, U = 100.0, E0 = 0.0, N0 = 0.0, Cell = 0.0;
		int32 Cols = 0, Rows = 0;
		TArray<int16> Z;
	};
	TSharedRef<FKept, ESPMode::ThreadSafe> Kept = MakeShared<FKept, ESPMode::ThreadSafe>();
	Kept->Actor = GetActorTransform();
	Kept->Aim = StageAim;
	Kept->Target = BoardTarget;
	Kept->Turn = StageTurn;
	Kept->U = UnitsPerMetre;
	Kept->E0 = GridE0;
	Kept->N0 = GridN0;
	Kept->Cell = GridCell;
	if (bRaised && GridCols > 0 && GridRows > 0 && GridZ.Num() == GridCols * GridRows)
	{
		Kept->Cols = GridCols;
		Kept->Rows = GridRows;
		Kept->Z = GridZ;
	}
	// (GroundZ's own steps, over the copy: the board point as the scene puts it in the world, into this actor's frame,
	// onto the stage, the grid's height there, and back up to the world)
	return [Kept](double X, double Y)
	{
		const FKept& K = *Kept;
		if (K.Cols <= 0 || K.Rows <= 0 || K.Cell <= 0.0)
		{
			return 0.0;
		}
		const FVector Local = K.Actor.InverseTransformPosition(FVector(Y * K.U, X * K.U, 0.0));
		const double DX = Local.Y / K.U - K.Target.X, DY = Local.X / K.U - K.Target.Y, C = FMath::Cos(K.Turn), S = FMath::Sin(K.Turn);
		const double East = K.Aim.X + DX * C + DY * S, North = K.Aim.Y - DX * S + DY * C;
		const int32 Col = FMath::FloorToInt((East - K.E0) / K.Cell), Row = FMath::FloorToInt((North - K.N0) / K.Cell);
		const double Height = Col < 0 || Row < 0 || Col >= K.Cols || Row >= K.Rows ? 0.0 : FMath::Max(0.0, static_cast<double>(K.Z[Row * K.Cols + Col]));
		return FMath::Max(0.0, K.Actor.TransformPosition(FVector(Local.X, Local.Y, Height * K.U)).Z / K.U);
	};
}

bool AAirStage::ShipAt(int32 Id, FVector& Out) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship)
	{
		return false;
	}
	Out = GetActorTransform().TransformPosition(Ship->Hull ? Ship->Hull->GetRelativeLocation() : Ship->Base);
	return true;
}

bool AAirStage::LieNow(int32 Id, FShipLie& Out) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship)
	{
		return false;
	}
	Out = FShipLie();
	LieOf(*Ship, Out);
	return true;
}

bool AAirStage::ShipLie(int32 Id, double& OutLong, FVector& OutBow, bool& bOutHarbour) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship)
	{
		return false;
	}
	OutLong = Ship->Long;
	bOutHarbour = Ship->bHarbour;
	// (a model is built with its bow toward -X)
	FVector Bow = GetActorRotation().RotateVector(FRotator(0.0, Ship->Yaw, 0.0).RotateVector(-FVector::ForwardVector));
	Bow.Z = 0.0;
	OutBow = Bow.GetSafeNormal();
	return !OutBow.IsNearlyZero();
}

bool AAirStage::ShipModel(int32 Id, FString& OutFile, FVector& OutStretch) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->Hull)
	{
		return false;
	}
	OutFile = Ship->File;
	OutStretch = Ship->Stretch;
	return true;
}

bool AAirStage::DeckUnder(const FVector& WorldAt, FVector& OutDeck, double Across) const
{
	const FTransform Frame = GetActorTransform();
	const FVector Local = Frame.InverseTransformPosition(WorldAt);
	for (const TPair<int32, FShip>& Pair : Ships)
	{
		const FShip& Ship = Pair.Value;
		// (a ship going down has no deck to stand on: what is laid for her end, her oil and the water boiling round her,
		// goes on the sea, or at the height the stage gives it; nor has one hidden, SetShown)
		if (Ship.bGone || Ship.SunkAt >= 0.0 || Ship.bHidden)
		{
			continue;
		}
		const double HalfLong = Ship.Long * 0.5 * UnitsPerMetre, HalfBeam = Ship.Beam * 0.5 * UnitsPerMetre;
		const FVector2D Off(Local.X - Ship.Base.X, Local.Y - Ship.Base.Y);
		if (Off.SizeSquared() > HalfLong * HalfLong + HalfBeam * HalfBeam)
		{
			continue;
		}
		const FVector Along = FRotator(0.0, Ship.Yaw, 0.0).RotateVector(FVector::ForwardVector);
		const double OnAlong = Off.X * Along.X + Off.Y * Along.Y, OnAcross = Off.Y * Along.X - Off.X * Along.Y;
		if (FMath::Abs(OnAlong) > HalfLong || FMath::Abs(OnAcross) > HalfBeam)
		{
			continue;
		}
		if (const ShipDecks::Grid* Decks = Ship.Hull ? DecksOf(Ship) : nullptr)
		{
			// (the deck or the roof that stands there on her model, as she is drawn leaning; where she has none, beside her
			// narrow bow, the sea)
			const FTransform Hers = Ship.Hull->GetRelativeTransform();
			const FVector On = Hers.InverseTransformPosition(Local) / UnitsPerMetre;
			double Up = 0.0;
			if (!ShipDecks::DeckAt(*Decks, On.X, On.Y, Up))
			{
				continue;
			}
			ShipDecks::Place Seat;
			if (Across > 0.0 && ShipDecks::Seat(*Decks, On.X, On.Y, Across, 1.0, Seat))
			{
				OutDeck = Frame.TransformPosition(Hers.TransformPosition(FVector(Seat.X, Seat.Y, Seat.Z) * UnitsPerMetre));
				return true;
			}
			OutDeck = Frame.TransformPosition(FVector(Local.X, Local.Y, Hers.TransformPosition(FVector(On.X, On.Y, Up) * UnitsPerMetre).Z));
			return true;
		}
		// (not known: a third of her height above her waterline, at most 9 m, as FShipLooks lays a burst on her then)
		const double Waterline = Ship.Hull ? Ship.Hull->GetRelativeLocation().Z : Ship.Base.Z;
		OutDeck = Frame.TransformPosition(FVector(Local.X, Local.Y, Waterline + FMath::Min(Ship.High * 0.3, 9.0) * UnitsPerMetre));
		return true;
	}
	return false;
}

const ShipDecks::Grid* AAirStage::DecksOf(const FShip& Ship) const
{
	static const bool bAsWere = FParse::Param(FCommandLine::Get(), TEXT("TheaterShipFiresAsWere"));
	if (bAsWere)
	{
		return nullptr;
	}
	if (Ship.Decks.IsValid())
	{
		return Ship.Decks->Good() ? Ship.Decks.Get() : nullptr;
	}
	if (!Ship.FineName.IsEmpty())
	{
		Ship.Decks = FineShips.IsValid() ? FineShips->Decks(Ship.FineName) : nullptr;
		return Ship.Decks.IsValid() && Ship.Decks->Good() ? Ship.Decks.Get() : nullptr;
	}
	const FString Key = FString::Printf(TEXT("%s|%s|%s|%s|%.1f"), *Ship.File, *Ship.Given.Class, *Ship.Given.Nation, *Ship.Stretch.ToCompactString(), Ship.Long);
	if (const TSharedPtr<ShipDecks::Grid, ESPMode::ThreadSafe>* Known = OlderDecks.Find(Key))
	{
		Ship.Decks = *Known;
		return Ship.Decks.IsValid() && Ship.Decks->Good() ? Ship.Decks.Get() : nullptr;
	}
	// (from her hull as it is drawn, whole: a ship broken in two has only her stern's half in it)
	const FProcMeshSection* Section = Ship.Hull && !Ship.Fore ? Ship.Hull->GetProcMeshSection(0) : nullptr;
	if (!Section || Section->ProcVertexBuffer.Num() == 0)
	{
		return nullptr;
	}
	std::vector<float> At;
	At.reserve(static_cast<size_t>(Section->ProcVertexBuffer.Num()) * 3);
	for (const FProcMeshVertex& Point : Section->ProcVertexBuffer)
	{
		At.push_back(static_cast<float>(Point.Position.X / UnitsPerMetre));
		At.push_back(static_cast<float>(Point.Position.Y / UnitsPerMetre));
		At.push_back(static_cast<float>(Point.Position.Z / UnitsPerMetre));
	}
	Ship.Decks = MakeShared<ShipDecks::Grid, ESPMode::ThreadSafe>(
		ShipDecks::Of(At.data(), At.size() / 3, Section->ProcIndexBuffer.GetData(), static_cast<size_t>(Section->ProcIndexBuffer.Num())));
	OlderDecks.Add(Key, Ship.Decks);
	return Ship.Decks->Good() ? Ship.Decks.Get() : nullptr;
}

void AAirStage::LieOf(const FShip& Ship, FShipLie& Lie) const
{
	Lie.World = GetActorTransform();
	// (her waterline where she lies now: settled, or going down, a late hit's burst stands on her, not above her)
	Lie.Base = Ship.Hull ? FVector(Ship.Base.X, Ship.Base.Y, Ship.Hull->GetRelativeLocation().Z) : Ship.Base;
	Lie.SeaZ = Ship.Base.Z;
	Lie.Yaw = Ship.Yaw;
	Lie.Long = Ship.Long;
	Lie.Beam = Ship.Beam;
	Lie.High = Ship.High;
	Lie.UnitsPerMetre = UnitsPerMetre;
	Lie.Goes = Ship.Goes;
	Lie.bSteel = bSteelHits;
	Lie.bAtSea = !Ship.bHarbour && !Ship.bDocked;
	Lie.Decks = DecksOf(Ship);
	Lie.Model = Ship.FineName.IsEmpty() ? nullptr : &Ship.FineName;
	if (!Lie.Decks || !Ship.Hull)
	{
		return;
	}
	const FRotator Leans = Ship.Hull->GetRelativeRotation();
	Lie.Pitch = Leans.Pitch;
	Lie.Roll = Leans.Roll;
	if (Ship.Fore)
	{
		Lie.bBroken = true;
		Lie.CutAt = Ship.Cut * Ship.Long;
		Lie.ForePitch = Ship.Fore->GetRelativeRotation().Pitch;
		Lie.ForeRoll = Ship.Fore->GetRelativeRotation().Roll;
		if (Ship.bTorn)
		{
			Lie.Base = Ship.Base;
			Lie.RestOff = Ship.Hull->GetRelativeLocation() - Ship.Base;
			Lie.ForeOff = Ship.Fore->GetRelativeLocation() - Ship.Base;
		}
	}
	if (const TArray<FVector4>* Tops = FunnelsOf.Find(Ship.Given.Id))
	{
		for (const FVector4& Top : *Tops)
		{
			const FVector At = FVector(Top.X, Top.Y, Top.Z) / UnitsPerMetre;
			if (!Lie.bFunnel || FMath::Abs(At.X) < FMath::Abs(Lie.Funnel.X))
			{
				Lie.Funnel = At;
				Lie.bFunnel = true;
			}
		}
	}
}

bool AAirStage::FireSeat(int32 Id, double Across, FVector& OutWorld)
{
	FShip* Ship = Ships.Find(Id);
	if (!Ship || Ship->bGone)
	{
		return false;
	}
	FShipLie Lie;
	LieOf(*Ship, Lie);
	if (!Lie.Decks)
	{
		return false;
	}
	if (!Ship->bLimpSeat)
	{
		Ship->LimpSeat = FShipLooks::FireSeat(Lie, -0.08, Across);
		Ship->bLimpSeat = true;
	}
	OutWorld = FShipLooks::InWorld(Lie, Ship->LimpSeat);
	return true;
}

bool AAirStage::FunnelTops(int32 Id, TArray<FVector4>& Out) const
{
	Out.Reset();
	const FShip* Ship = Ships.Find(Id);
	const TArray<FVector4>* Tops = FunnelsOf.Find(Id);
	if (!Ship || !Ship->Hull || Ship->bGone || Ship->SunkAt >= 0.0 || Ship->bHidden || !Tops || Tops->Num() == 0)
	{
		return false;
	}
	// (her hull where it is drawn now: along her course, listing and trimmed as she is)
	const FTransform Frame = Ship->Hull->GetComponentTransform();
	for (const FVector4& Top : *Tops)
	{
		const FVector At = Frame.TransformPosition(FVector(Top.X, Top.Y, Top.Z));
		Out.Add(FVector4(At.X, At.Y, At.Z, Top.W));
	}
	return true;
}

bool AAirStage::SocketAt(int32 Id, const FString& Name, FVector& OutWorld, FVector& OutWay) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->Hull || Ship->bGone || Ship->SunkAt >= 0.0 || Ship->bHidden || Ship->File.IsEmpty())
	{
		return false;
	}
	// (a gun drawn trained, TrainGun: its muzzle at its barrel's end as it is laid and run back now, and its bore's way)
	for (const FShip::FGun& Gun : Ship->Guns)
	{
		if (Gun.bMuzzle && Gun.Barrel && Name == TEXT("muzzle.") + Gun.Part + TEXT(".1"))
		{
			const FTransform Barrel = Gun.Barrel->GetComponentTransform();
			OutWorld = Barrel.TransformPosition(Gun.Muzzle);
			OutWay = Barrel.TransformVectorNoScale(Gun.Bore).GetSafeNormal();
			return true;
		}
	}
	const FVector* Socket = StageParts::SocketsOf(Ship->File).Find(Name);
	if (!Socket)
	{
		return false;
	}
	// (fitted as her model is, as her funnels' sockets are, on her hull where it is drawn now; her model's bow is its -X, so
	// a socket forward of her middle lies toward -X)
	const FTransform Frame = Ship->Hull->GetComponentTransform();
	OutWorld = Frame.TransformPosition(*Socket * Ship->Stretch * UnitsPerMetre);
	OutWay = Frame.TransformVectorNoScale(FVector(Socket->X < 0.0 ? -1.0 : 1.0, 0.0, 0.0)).GetSafeNormal();
	return true;
}

bool AAirStage::SearchlightAt(int32 Id, bool bStarboard, FVector& OutWorld) const
{
	const FShip* Ship = Ships.Find(Id);
	const ShipLamps::Place* Lamp = Ship && Ship->Hull && !Ship->Fore && !Ship->bGone && !Ship->bHidden && !Ship->FineName.IsEmpty()
		? ShipLamps::Of(TCHAR_TO_UTF8(*Ship->FineName))
		: nullptr;
	if (!Lamp)
	{
		return false;
	}
	// (her model's bow is its -X and her starboard its -Y, as her sockets are kept)
	const FVector Mine(-Lamp->Fore, bStarboard ? -Lamp->Out : Lamp->Out, Lamp->Up);
	OutWorld = Ship->Hull->GetComponentTransform().TransformPosition(Mine * Ship->Stretch * UnitsPerMetre);
	return true;
}

int32 AAirStage::LightGunAt(int32 Id, int32 Stream, double Now, FVector& InOutAim, FVector& InOutMuzzle, bool& OutHolds)
{
	FShip* Ship = Ships.Find(Id);
	OutHolds = false;
	if (!Ship || !Ship->Hull || Ship->bGone || Ship->SunkAt >= 0.0 || Ship->bHidden || Ship->File.IsEmpty() || Stream < 0)
	{
		return 0;
	}
	const int32 Gun = PickLightGun(Id, *Ship, Stream, Now, true, InOutAim, InOutMuzzle, OutHolds);
	if (Gun > 0 && !OutHolds)
	{
		CrewGunFires(Id, Gun);
	}
	return Gun;
}

ShipGunPlaces::Ship& AAirStage::LightGunsOf(FShip& Ship) const
{
	if (!Ship.LightGuns.IsValid())
	{
		std::vector<ShipGunPlaces::Place> Guns;
		StageParts::SocketsOf(Ship.File, &Guns);
		Ship.LightGuns = MakeShared<ShipGunPlaces::Ship>(std::move(Guns));
	}
	return *Ship.LightGuns;
}

void AAirStage::TrainGun(int32 Id, const FString& Mount, double Bearing, double Elevation, double Back)
{
	FShip* Ship = Ships.Find(Id);
	if (!Ship)
	{
		return;
	}
	for (FShip::FGun& Gun : Ship->Guns)
	{
		if (Gun.Part != Mount || !Gun.Mount || !Gun.Barrel)
		{
			continue;
		}
		// (the model's own turns, about its own axes: the mount plus clockwise seen from above, from where it lies stowed,
		// no further than its limits; the barrel plus lifting its muzzle; and back along its own length as it fires)
		const double Turn = FMath::Clamp(FMath::UnwindDegrees(Bearing - Gun.Rest), Gun.Least, Gun.Most);
		const double Lift = FMath::Clamp(Elevation, Gun.LiftLeast, Gun.LiftMost);
		const FQuat Lifted(Gun.LiftAxis, FMath::DegreesToRadians(Lift));
		Gun.Mount->SetRelativeRotation(FQuat(Gun.TurnAxis, FMath::DegreesToRadians(Turn)));
		Gun.Barrel->SetRelativeLocationAndRotation(Gun.BarrelAt + Lifted.RotateVector(Gun.Slide * (FMath::Clamp(Back, 0.0, 1.0) * Gun.SlideMost * UnitsPerMetre)), Lifted);
	}
}

bool AAirStage::GunDeck(int32 Id, const FString& Mount, double Fore, double Right, double Up, FVector& OutWorld, FQuat& OutHer) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->Hull || Ship->bGone || Ship->SunkAt >= 0.0 || Ship->bHidden)
	{
		return false;
	}
	const FShip::FGun* Gun = Ship->Guns.FindByPredicate([&Mount](const FShip::FGun& Each) { return Each.Part == Mount && Each.Mount; });
	if (!Gun)
	{
		return false;
	}
	// (her model's bow is its -X and her starboard its -Y; the mount's middle where it stands on her, in her hull's frame)
	const FTransform Frame = Ship->Hull->GetComponentTransform();
	const FVector Middle = Gun->Mount->GetRelativeLocation();
	OutWorld = Frame.TransformPosition(FVector(Middle.X - Fore * Ship->Stretch.X * UnitsPerMetre, Middle.Y - Right * Ship->Stretch.Y * UnitsPerMetre, Up * Ship->Stretch.Z * UnitsPerMetre));
	OutHer = Frame.GetRotation() * FQuat(FVector::UpVector, UE_DOUBLE_PI);
	return true;
}

void AAirStage::PutOut(int32 Id, double Now)
{
	if (Ships.Contains(Id))
	{
		Looks.PutOut(Id, Now);
	}
}

bool AAirStage::BreakOf(int32 Id, FVector& OutWorld, double& OutAt) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->Fore || Ship->SunkAt < 0.0)
	{
		return false;
	}
	// (her cut, as Sink made it: Cut of her length from amidships toward the model's +X, her stern; on the sea's face)
	const FVector Along = FRotator(0.0, Ship->Yaw, 0.0).RotateVector(FVector::ForwardVector);
	OutWorld = GetActorTransform().TransformPosition(Ship->Base + Along * (Ship->Cut * Ship->Long * UnitsPerMetre));
	OutAt = Ship->SunkAt;
	return true;
}

bool AAirStage::TornMouth(int32 Id, double Now, FVector& OutWorld) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->Fore || !Ship->bTorn || Ship->SunkAt < 0.0)
	{
		return false;
	}
	// (as MoveShip lays that part: from the cut it goes on toward amidships and past it)
	const double T = FMath::Max(0.0, Now - Ship->SunkAt) / FMath::Max(Ship->Pace, 0.25), Long = (0.5 + FMath::Abs(Ship->Cut)) * Ship->Long;
	double Off = 0.0, Over = 0.0;
	if (!ShipTorn::Mouth(ShipTorn::Lies(T, false, Long, Ship->High), Long, 0.25 * Ship->Beam, Off, Over))
	{
		return false;
	}
	const FVector Along = FRotator(0.0, Ship->Yaw, 0.0).RotateVector(FVector::ForwardVector);
	OutWorld = GetActorTransform().TransformPosition(Ship->Base + (Along * (Ship->Cut * Ship->Long + (Ship->Cut < 0.0 ? Off : -Off)) + FVector(0.0, 0.0, Over + 1.0)) * UnitsPerMetre);
	return true;
}

FVector AAirStage::TowardSun() const
{
	const double Heading = FMath::DegreesToRadians(SunAzimuth) - StageTurn, Up = FMath::DegreesToRadians(SunElevation);
	const FVector Local(FMath::Cos(Up) * FMath::Cos(Heading), FMath::Cos(Up) * FMath::Sin(Heading), FMath::Sin(Up));
	return GetActorRotation().RotateVector(Local).GetSafeNormal();
}

void AAirStage::SmokeFeet(int32 Id, double Near, TArray<FVector>& Out) const
{
	const FShip* Her = Ships.Find(Id);
	const FVector HerAt = Her ? Her->Base : FVector::ZeroVector;
	for (const TPair<int32, FShip>& Pair : Ships)
	{
		const FShip& Ship = Pair.Value;
		const bool bNeighbour = Her && FVector::Dist(Ship.Base, HerAt) <= Near * UnitsPerMetre;
		if (Ship.Hits > 0 || Ship.SunkAt >= 0.0 || bNeighbour)
		{
			Out.Add(GetActorTransform().TransformPosition(Ship.Base));
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// The stage's file.

void AAirStage::SetOpenSun(double Bearing, double Height)
{
	SunAzimuth = Bearing;
	SunElevation = FMath::Clamp(Height, 2.0, 89.0);
}

void AAirStage::SetHarbour(const std::vector<std::vector<std::pair<double, double>>>& InLand, const std::vector<std::vector<double>>& InYard, const std::vector<std::vector<double>>& InTanks)
{
	auto Rows = [](const std::vector<std::vector<double>>& From, TArray<TArray<double>>& To)
	{
		To.Reset();
		for (const std::vector<double>& Row : From)
		{
			To.Emplace(Row.data(), static_cast<int32>(Row.size()));
		}
	};
	Harbour.Land = InLand;
	Rows(InYard, Harbour.Yard);
	Rows(InTanks, Harbour.Tanks);
}

void AAirStage::ReadHarbour()
{
	// (item 216: no file. The land is there for what is read of a stage's: the picture of the shore, which stills the water
	// behind it (MovingSea), and the heights, by which a bomb falls on land or in the water and a ship settles on the
	// bottom. The scene lays the ground itself, so BuildGround has nothing to do here)
	constexpr double Round = 14000.0, Fields = 6500.0, Square = 25.0, High = AirGround::BoardLand::LandHigh;
	Palette.Reset();
	PaletteNames.Reset();
	Parts.Reset();
	const AirShore::Land Coast(Harbour.Land);
	const AirShore::Sheet Near = Coast.Lay({ StageAim.X - Round, StageAim.Y - Round, StageAim.X + Round, StageAim.Y + Round }, nullptr, 2000.0);
	FMeshPart& Dry = Parts.AddDefaulted_GetRef();
	Dry.Name = TEXT("land");
	for (const AirShore::Pt& Point : Near.At)
	{
		Dry.Points.Add(FVector(Point.first, Point.second, High));
		Dry.Paints.Add(0);
	}
	Dry.Triangles.Append(Near.Tris.data(), static_cast<int32>(Near.Tris.size()));
	// (the breakwaters hold the sea off as the land does)
	FMeshPart& Works = Parts.AddDefaulted_GetRef();
	Works.Name = TEXT("works");
	for (const TArray<double>& Row : Harbour.Yard)
	{
		if (Row.Num() < 8 || static_cast<int32>(Row[7]) != StageParts::Mole)
		{
			continue;
		}
		const double Compass = FMath::DegreesToRadians(Row[6]);
		const FVector2D Middle(Row[0], Row[1]), Along(FMath::Sin(Compass) * Row[3] * 0.5, FMath::Cos(Compass) * Row[3] * 0.5), Across(FMath::Cos(Compass) * Row[4], -FMath::Sin(Compass) * Row[4]);
		const int32 First = Works.Points.Num();
		for (const FVector2D& Corner : { Middle - Along - Across, Middle + Along - Across, Middle + Along + Across, Middle - Along + Across })
		{
			Works.Points.Add(FVector(Corner, High));
			Works.Paints.Add(0);
		}
		Works.Triangles.Append({ First, First + 1, First + 2, First, First + 2, First + 3 });
	}
	if (Works.Points.Num() == 0)
	{
		Parts.Pop();
	}
	Tanks = Harbour.Tanks;
	Yard = Harbour.Yard;
	Hangars.Reset();
	Palms.Reset();
	Land.reset();
	Runways.Reset();
	TestBook.Reset();
	GridE0 = StageAim.X - Fields;
	GridN0 = StageAim.Y - Fields;
	GridCell = Square;
	GridCols = GridRows = FMath::RoundToInt(2.0 * Fields / Square);
	const std::vector<uint8_t> Dries = Coast.Squares(GridE0, GridN0, GridCell, GridCols, GridRows);
	GridZ.SetNumUninitialized(GridCols * GridRows);
	for (int32 K = 0; K < GridZ.Num(); ++K)
	{
		GridZ[K] = Dries[static_cast<size_t>(K)] ? static_cast<int16>(High) : 0;
	}
}

bool AAirStage::ReadStage(const FString& Key)
{
	if (Key == TEXT("sea"))
	{
		// (AIR-SCENE.md item 215: the open sea, no file. Its one mesh is a point a thousand kilometres off, so Raise leaves
		// its land out as past LandReach, just as it does Midway's for the strike on the carriers; the sun is SetOpenSun's)
		Palette.Reset();
		PaletteNames.Reset();
		Parts.Reset();
		FMeshPart& Shore = Parts.AddDefaulted_GetRef();
		Shore.Name = TEXT("the nearest shore");
		Shore.Points.Add(FVector(1.0e6, 0.0, 0.0));
		Shore.Paints.Add(0);
		Tanks.Reset();
		Hangars.Reset();
		Palms.Reset();
		Yard.Reset();
		Land.reset();
		Runways.Reset();
		GridCols = GridRows = 0;
		GridZ.Reset();
		TestBook.Reset();
		return true;
	}
	if (Key == TEXT("harbour"))
	{
		ReadHarbour();
		return Parts.Num() > 0;
	}
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("Stages") / (Key + TEXT(".json"));
	FString Text;
	TSharedPtr<FJsonObject> File;
	if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), File) || !File.IsValid())
	{
		UE_LOG(LogTheater, Warning, TEXT("Stage: %s is missing or unreadable (tools/stages/mesh.py makes it)."), *Path);
		return false;
	}
	Palette.Reset();
	PaletteNames.Reset();
	const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
	if (File->TryGetArrayField(TEXT("palette"), List))
	{
		for (const TSharedPtr<FJsonValue>& Item : *List)
		{
			const TSharedPtr<FJsonObject>* Paint = nullptr;
			FString Hex, PaintName;
			const bool bPaint = Item->TryGetObject(Paint);
			Palette.Add(bPaint && (*Paint)->TryGetStringField(TEXT("hex"), Hex) ? FColor::FromHex(Hex) : FColor(128, 128, 128));
			if (bPaint)
			{
				(*Paint)->TryGetStringField(TEXT("name"), PaintName);
			}
			PaletteNames.Add(PaintName);
		}
	}
	Parts.Reset();
	if (File->TryGetArrayField(TEXT("meshes"), List))
	{
		for (const TSharedPtr<FJsonValue>& Item : *List)
		{
			const TSharedPtr<FJsonObject>* Mesh = nullptr;
			if (!Item->TryGetObject(Mesh))
			{
				continue;
			}
			FMeshPart& Part = Parts.AddDefaulted_GetRef();
			(*Mesh)->TryGetStringField(TEXT("name"), Part.Name);
			const TArray<double> V = StageParts::Numbers((*Mesh)->TryGetField(TEXT("v")));
			const TArray<double> C = StageParts::Numbers((*Mesh)->TryGetField(TEXT("c")));
			const TArray<double> T = StageParts::Numbers((*Mesh)->TryGetField(TEXT("t")));
			if (V.Num() != C.Num() * 3 || T.Num() % 3 != 0 || (T.Num() > 0 && C.Num() == 0)) // (triangles with no points: the pre-check on round 6)
			{
				UE_LOG(LogTheater, Warning, TEXT("Stage: the %s mesh of %s does not add up; left out."), *Part.Name, *Key);
				Parts.Pop();
				continue;
			}
			// (decimetres in the file, to keep it small)
			Part.Points.Reserve(C.Num());
			for (int32 K = 0; K + 2 < V.Num(); K += 3)
			{
				Part.Points.Add(FVector(V[K], V[K + 1], V[K + 2]) * 0.1);
			}
			for (const double Paint : C)
			{
				Part.Paints.Add(FMath::Clamp(static_cast<int32>(Paint), 0, FMath::Max(Palette.Num() - 1, 0)));
			}
			for (const double Index : T)
			{
				const int32 I = static_cast<int32>(Index);
				Part.Triangles.Add(Part.Points.IsValidIndex(I) ? I : 0);
			}
		}
	}
	auto Rows = [&File](const TCHAR* Field, TArray<TArray<double>>& Out)
	{
		Out.Reset();
		const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
		if (File->TryGetArrayField(Field, Items))
		{
			for (const TSharedPtr<FJsonValue>& Item : *Items)
			{
				Out.Add(StageParts::Numbers(Item));
			}
		}
	};
	Rows(TEXT("tanks"), Tanks);
	Rows(TEXT("hangars"), Hangars);
	Rows(TEXT("palms"), Palms);
	Rows(TEXT("yard"), Yard);
	Land.reset();
	Runways.Reset();
	if (File->TryGetArrayField(TEXT("runways"), List))
	{
		for (const TSharedPtr<FJsonValue>& Item : *List)
		{
			const TSharedPtr<FJsonObject>* Row = nullptr;
			if (!Item->TryGetObject(Row))
			{
				continue;
			}
			const TArray<double> At = StageParts::Numbers((*Row)->TryGetField(TEXT("at")));
			double Heading = 0.0, Long = 0.0;
			if (At.Num() < 2 || !(*Row)->TryGetNumberField(TEXT("heading"), Heading) || !(*Row)->TryGetNumberField(TEXT("len"), Long))
			{
				continue;
			}
			FStageRunway& Runway = Runways.AddDefaulted_GetRef();
			(*Row)->TryGetStringField(TEXT("name"), Runway.Name);
			Runway.At = FVector2D(At[0], At[1]);
			Runway.Heading = FMath::DegreesToRadians(Heading);
			Runway.Long = Long;
		}
	}
	const TSharedPtr<FJsonObject>* Sun = nullptr;
	if (File->TryGetObjectField(TEXT("sun"), Sun))
	{
		(*Sun)->TryGetNumberField(TEXT("azimuth"), SunAzimuth);
		(*Sun)->TryGetNumberField(TEXT("elevation"), SunElevation);
	}
	const TSharedPtr<FJsonObject>* Ground = nullptr;
	GridCols = GridRows = 0;
	GridZ.Reset();
	if (File->TryGetObjectField(TEXT("ground"), Ground))
	{
		(*Ground)->TryGetNumberField(TEXT("e0"), GridE0);
		(*Ground)->TryGetNumberField(TEXT("n0"), GridN0);
		(*Ground)->TryGetNumberField(TEXT("cell"), GridCell);
		(*Ground)->TryGetNumberField(TEXT("cols"), GridCols);
		(*Ground)->TryGetNumberField(TEXT("rows"), GridRows);
		const TArray<double> Z = StageParts::Numbers((*Ground)->TryGetField(TEXT("z")));
		if (Z.Num() == GridCols * GridRows)
		{
			GridZ.Reserve(Z.Num());
			for (const double H : Z)
			{
				GridZ.Add(static_cast<int16>(FMath::Clamp(H, -32000.0, 32000.0)));
			}
		}
		else
		{
			GridCols = GridRows = 0;
		}
	}
	const TSharedPtr<FJsonObject>* Test = nullptr;
	TestBook.Reset();
	if (File->TryGetObjectField(TEXT("test"), Test))
	{
		TestBook = *Test;
	}
	return Parts.Num() > 0;
}

// ---------------------------------------------------------------------------------------------------------------
// Building it.

bool AAirStage::Raise(const FString& Key, const FVector2D& Aim, double Turn, const FVector2D& Target, double InUnitsPerMetre, FBattleEffects* InEffects)
{
	// A second Raise on one actor (another battle, another stage) first takes down what the first one put up.
	for (TObjectPtr<UTheaterStillMesh>& Mesh : StillMeshes)
	{
		if (Mesh)
		{
			Mesh->DestroyComponent();
		}
	}
	StillMeshes.Reset();
	for (TObjectPtr<UProceduralMeshComponent>& Mesh : ShipMeshes)
	{
		if (Mesh)
		{
			Mesh->DestroyComponent();
		}
	}
	ShipMeshes.Reset();
	DropGunPieces();
	Ships.Reset();
	if (Crews.IsValid())
	{
		Crews->Clear();
	}
	OilLit.Reset();
	TanksAlight.Reset();
	// (each stage its own run of looks: the same strike on the same stage looks the same each time it is played)
	Looks.Begin(Fates::NameKey(std::string(TCHAR_TO_UTF8(*Key))) ^ 238u);
	bRaised = false;
	StageKey = Key;
	StageAim = Aim;
	StageTurn = Turn;
	BoardTarget = Target;
	UnitsPerMetre = FMath::Max(InUnitsPerMetre, 0.001);
	Effects = InEffects;
	if (!ReadStage(Key))
	{
		return false;
	}
	UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_MapSurface.M_MapSurface"));
	if (!Surface)
	{
		UE_LOG(LogTheater, Warning, TEXT("Stage: M_MapSurface is missing (Tools/build_content.py makes it); the default material stands in."));
		Surface = UMaterial::GetDefaultMaterial(MD_Surface);
	}
	// (without the campaign map's own parts, the same to see: Battle/FieldPaint.h)
	UMaterialInterface* Plain = FieldPaint::Surface(Surface);
	UMaterialInterface* Steel = FieldPaint::Steel(Surface);
	auto Ink = [this](UMaterialInterface* On, float Roughness, float Specular)
	{
		UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(On, this);
		Made->SetScalarParameterValue(TEXT("Roughness"), Roughness);
		Made->SetScalarParameterValue(TEXT("Specular"), Specular);
		Made->SetScalarParameterValue(TEXT("Grain"), 0.0f);
		Made->SetScalarParameterValue(TEXT("Tooth"), 0.0f);
		return Made;
	};
	GroundInk = Ink(Plain, 0.9f, 0.15f);
	// The ground's own grain, finer than its points are apart: the campaign map's noise at two sizes, one tile to
	// 1,800 m and one to 260 m of the stage (AirGround paints the broader patches point by point; the art director's
	// mottle at two scales on build 1734). -TheaterGroundGrain= tunes it, 0 for none.
	float GroundGrain = 0.28f;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterGroundGrain="), GroundGrain);
	GroundInk->SetScalarParameterValue(TEXT("Grain"), FMath::Clamp(GroundGrain, 0.0f, 1.0f));
	GroundInk->SetScalarParameterValue(TEXT("GrainTilingCoarse"), static_cast<float>(1.0 / (1800.0 * UnitsPerMetre)));
	GroundInk->SetScalarParameterValue(TEXT("GrainTilingFine"), static_cast<float>(1.0 / (260.0 * UnitsPerMetre)));
	// (the shallows and the reef take no grain: their open-sea edge is painted the sea's colour to vanish into it, and
	// the sea has none; the cloud pre-check on round 6)
	WaterInk = Ink(Plain, 0.9f, 0.15f);
	SeaInk = Ink(Plain, 0.2f, 0.5f); // (a tighter sun path on the water)
	SteelInk = Ink(Steel, 0.55f, 0.4f);
	// Land that lies past LandReach from the raid's aim is left out, its ground with it (the flight core and the clouds
	// have the sea there): a strike on a fleet is fought at sea. Midway's atoll, 38 km from the fleet's aim, showed
	// through the haze as a pale flat ring a quarter of the picture wide (the art director on build 1756's Midway 05:
	// the carriers were fought far out at sea, beyond sight of the island; open ocean is the picture).
	double LandOut = TNumericLimits<double>::Max();
	for (const FMeshPart& Part : Parts)
	{
		for (const FVector& Point : Part.Points)
		{
			LandOut = FMath::Min(LandOut, FVector2D::Distance(FVector2D(Point.X, Point.Y), Aim));
		}
	}
	const bool bLand = LandOut <= LandReach;
	// (the moving sea where it has been built: the open sea and the painted shallows and reef over it alike)
	if (UMaterialInstanceDynamic* Moving = MovingSea(bLand))
	{
		SeaInk = Moving;
		WaterInk = Moving;
	}
	BuildSea();
	if (bLand)
	{
		BuildGround();
		BuildWorks();
	}
	else
	{
		GridCols = GridRows = 0;
		GridZ.Reset();
	}
	bRaised = true;
	const FString LeftOut = bLand ? FString() : FString::Printf(TEXT("; its land left out, %.1f km from the aim (past %.0f km: a fight at sea)"), LandOut / 1000.0, LandReach / 1000.0);
	UE_LOG(LogTheater, Display, TEXT("Stage: %s raised, %d meshes, %d tanks, %d hangars, %d yard blocks, %d palms, the ground on a %d by %d grid%s."),
		*Key, Parts.Num(), Tanks.Num(), Hangars.Num(), Yard.Num(), Palms.Num(), GridCols, GridRows, *LeftOut);
	return true;
}

FVector2D AAirStage::ShoreAt(double East, double North) const
{
	return FVector2D((East - ShoreWest) / ShoreSpan, (North - ShoreSouth) / ShoreSpan);
}

UMaterialInstanceDynamic* AAirStage::MovingSea(bool bShore)
{
	// THE MOVING SEA (Brian, 21 November 05:53Z: "make the water more detailed in the pearl harbor air battle scene").
	// M_StageSea keeps the mesh's colours and lays over them six reads of the ripples picture, at three sizes (a swell,
	// a chop, ripples), each twice at its own heading off the trade wind, travelling downwind at the speed of its waves,
	// so the sun's path breaks into moving glitter; over them the wind's gusts in broad patches, whitecaps on the open
	// sea, and the harbour calm (Tools/build_content.py, build_stage_sea).
	static const bool bFlat = FParse::Param(FCommandLine::Get(), TEXT("TheaterFlatSea"));
	if (bFlat)
	{
		return nullptr;
	}
	UMaterialInterface* Moving = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_StageSea.M_StageSea"));
	if (!Moving)
	{
		UE_LOG(LogTheater, Warning, TEXT("Stage: M_StageSea is missing (run Tools/build_content.sh once to make it); the sea is drawn still."));
		return nullptr;
	}
	if (!SeaRipples)
	{
		TArray<FColor> Pixels;
		CampaignTextures::MakeWaterBumps(Pixels);
		SeaRipples = CampaignTextures::Create(CampaignTextures::DetailSize, CampaignTextures::DetailSize, Pixels, false, true,
			MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("StageSeaRipples")));
	}
	UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(Moving, this);
	Made->SetTextureParameterValue(TEXT("Ripples"), SeaRipples);
	// (-TheaterSeaWaves= scales how much the waves lean the water: 0 is a still sheet, 1 as made)
	float Strength = 1.0f;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaWaves="), Strength);
	const double WorldPerMetre = UnitsPerMetre * FMath::Max(GetActorScale3D().X, 0.0001);
	// (downwind, as BuildSea lays the trade wind's streaks, turned into the world's frame; a fleet action's own wind
	// where SetSeaWind gave one)
	const double Downwind = FMath::DegreesToRadians(HeadingToYaw(FMath::DegreesToRadians(SeaDownwind) - StageTurn));
	// THE FLEET ACTION'S OWN SEA (SetSeaWind; Brian, 21 November 23:37Z: "make the water more realistic"). With a wind
	// given, the sea is that wind's, against the trade wind's 7.5 m/s it was made for (the art director's fleet water
	// targets, 23:44Z): the chop as long as the square of the wind has it (a sea the wind has raised runs about
	// 0.83 U^2 metres from crest to crest), the swell with the wind, each read travelling at its own waves' speed and its
	// slopes a little steeper in a stronger wind; the whitecaps over as much of the sea as Monahan's 3.84e-6 U^3.41
	// covers, against the trade wind's share, bigger (0.8 m across at Beaufort 3, 1.2 at 4, 2 at 5, 3 at 6), flashing
	// longer and leaving more foam behind. With none, Pearl's sea as made.
	const bool bWind = SeaWind > 0.0;
	const double Wind = bWind ? FMath::Clamp(SeaWind, 2.0, 14.0) : 7.5;
	auto Knots = [Wind](const double (&At)[4], const double (&Is)[4])
	{
		if (Wind <= At[0]) return Is[0];
		for (int32 K = 1; K < 4; ++K)
		{
			if (Wind <= At[K]) return Is[K - 1] + (Is[K] - Is[K - 1]) * (Wind - At[K - 1]) / (At[K] - At[K - 1]);
		}
		return Is[3];
	};
	static const double Forces[4] = { 4.4, 6.7, 9.4, 12.3 }; // (the middle of Beaufort 3, 4, 5 and 6, metres a second)
	static const double CapSizes[4] = { 0.8, 1.2, 2.0, 3.0 }, FoamLives[4] = { 0.3, 1.0, 1.6, 2.0 };
	const double ChopScale = FMath::Clamp(FMath::Square(Wind / 7.5), 0.35, 2.4), SwellScale = FMath::Clamp(Wind / 7.5, 0.6, 1.6);
	const double Steep = FMath::Clamp(0.8 + 0.4 * (Wind - 4.0) / 7.0, 0.75, 1.25);
	// (the whitecaps' picture's own caps are 1.9 m across on the whole, 0.8 m to 4.7 m: Pearl's from high up passed at
	// that, but the fleet camera's low eye saw them ten times too big as smudges, the Mac's first sea frames)
	const double CapScale = Knots(Forces, CapSizes) / 1.9;
	const FVector Way = GetActorTransform().TransformVectorNoScale(FVector(FMath::Cos(Downwind), FMath::Sin(Downwind), 0.0)).GetSafeNormal2D();
	const double Base = FMath::Atan2(Way.Y, Way.X);
	// Each read: the picture's length in metres (its slopes run from a seventh of it down to a fifty-sixth); its
	// heading off the wind, degrees; how fast it travels, metres a second, about the speed of waves a seventh of its
	// length long (the square root of g L over two pi); how much it leans the water. The trade wind's sea in the lee
	// of Oahu: a low swell, a lively chop, and ripples over all.
	struct FRead
	{
		const TCHAR* Name;
		double Length, Off, Speed, Lean;
	};
	static const FRead Reads[] = {
		{ TEXT("SwellA"), 320.0, 0.0, 8.4, 0.10 }, { TEXT("SwellB"), 410.0, 14.0, 9.5, 0.08 },
		{ TEXT("ChopA"), 64.0, 25.0, 3.8, 0.11 }, { TEXT("ChopB"), 80.0, -18.0, 4.2, 0.09 },
		{ TEXT("RippleA"), 13.0, -40.0, 1.7, 0.08 }, { TEXT("RippleB"), 17.0, 55.0, 1.9, 0.07 },
	};
	for (const FRead& Given : Reads)
	{
		FRead Read = Given;
		if (bWind)
		{
			// (the swell's two reads, then the chop's, then the ripples', which the wind's own puffs keep as they are)
			const int32 Which = static_cast<int32>(&Given - Reads);
			const double Scale = Which < 2 ? SwellScale : Which < 4 ? ChopScale : 1.0;
			Read.Length *= Scale;
			Read.Speed = FMath::Sqrt(9.81 * (Read.Length / 7.0) / (2.0 * UE_DOUBLE_PI));
			Read.Lean *= Which < 4 ? Steep : 1.0;
		}
		const double Heading = Base + FMath::DegreesToRadians(Read.Off);
		const double Across = Read.Length * WorldPerMetre;
		Made->SetVectorParameterValue(Read.Name, FLinearColor(static_cast<float>(FMath::Cos(Heading) / Across), static_cast<float>(FMath::Sin(Heading) / Across),
			static_cast<float>(Read.Speed / Read.Length), static_cast<float>(Read.Lean * FMath::Max(Strength, 0.0f))));
	}
	// (past about 6 km the waves are finer than the picture's pixels: they fold into a rougher, broader sun path)
	Made->SetScalarParameterValue(TEXT("FarDepth"), static_cast<float>(6000.0 * WorldPerMetre));
	if (!SeaWaves)
	{
		TArray<FColor> Pixels;
		CampaignTextures::MakeWaves(Pixels);
		SeaWaves = CampaignTextures::Create(CampaignTextures::DetailSize, CampaignTextures::DetailSize, Pixels, false, true,
			MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("StageSeaWaves")));
	}
	Made->SetTextureParameterValue(TEXT("Waves"), SeaWaves);
	// A read of a picture laid along the wind: its length in metres, its heading off the wind, how fast it slides
	// downwind (metres a second) and how much it does.
	auto Slid = [&](const TCHAR* Name, double Length, double Off, double Speed, double Amount)
	{
		const double Heading = Base + FMath::DegreesToRadians(Off);
		const double Across = Length * WorldPerMetre;
		Made->SetVectorParameterValue(Name, FLinearColor(static_cast<float>(FMath::Cos(Heading) / Across), static_cast<float>(FMath::Sin(Heading) / Across),
			static_cast<float>(Speed / Length), static_cast<float>(Amount)));
	};
	// Cat's-paws and slicks: patches some hundreds of metres across the wind and four times as long along it, riding
	// the trade wind at about its own speed (15 knots). (The art director, 07:20Z: drawn out 3 to 5 times along the wind.)
	const double GustAcross = 2400.0, GustAlong = GustAcross * 4.0;
	Slid(TEXT("Gusts"), GustAlong, 0.0, Wind, FMath::Clamp(Strength, 0.0f, 1.0f));
	Made->SetVectorParameterValue(TEXT("GustsAcross"), FLinearColor(static_cast<float>(-FMath::Sin(Base) / (GustAcross * WorldPerMetre)),
		static_cast<float>(FMath::Cos(Base) / (GustAcross * WorldPerMetre)), 0.0f, 0.0f));
	// (their edges broken into fingers some 50 to 200 m across, riding with them; the art director on v3, 08:07Z)
	Slid(TEXT("GustFingers"), 600.0, 0.0, Wind, 0.6 * FMath::Clamp(Strength, 0.0f, 1.0f));
	// Whitecaps: the whitecaps' picture read twice, 160 and 190 m to it, drifting downwind with the water at about a
	// metre a second while each crest runs on through its foam (the art director's notes, 07:20Z); put out of step
	// from place to place by the waves picture's slow unevenness, 640 m to it, so its repeats do not break together;
	// from 400 m out drawn as specks, fully so 1.1 km further, and gone between 4 and 10 km.
	if (!SeaFoam)
	{
		const std::vector<uint8_t> Foam = SeaFace::MakeFoam(512, 160.0);
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(512 * 512);
		for (int32 K = 0; K < Pixels.Num(); ++K)
		{
			Pixels[K] = FColor(Foam[K * 4], Foam[K * 4 + 1], Foam[K * 4 + 2], Foam[K * 4 + 3]);
		}
		SeaFoam = CampaignTextures::Create(512, 512, Pixels, false, true, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("StageSeaFoam")));
	}
	Made->SetTextureParameterValue(TEXT("Foam"), SeaFoam);
	const double Caps = FMath::Clamp(Strength, 0.0f, 1.5f);
	if (bWind)
	{
		// (a whitecap's picture as much bigger as its caps, its crest as much longer running down them; how many break,
		// and how long they flash and their foam lasts, by the wind)
		Slid(TEXT("FoamA"), 160.0 * CapScale, 0.0, 0.8 * Wind / 7.5, Caps);
		Slid(TEXT("FoamB"), 190.0 * CapScale, 5.0, 1.0 * Wind / 7.5, Caps);
		const double Covered = 3.84e-6 * FMath::Pow(Wind, 3.41), TradeCovered = 3.84e-6 * FMath::Pow(7.5, 3.41);
		Made->SetScalarParameterValue(TEXT("CapShare"), static_cast<float>(FMath::Clamp(Covered / TradeCovered, 0.03, 4.0)));
		Made->SetScalarParameterValue(TEXT("TailLife"), static_cast<float>(Knots(Forces, FoamLives)));
		Made->SetScalarParameterValue(TEXT("FoamRun"), static_cast<float>(1.8 * FMath::Sqrt(CapScale)));
		Made->SetScalarParameterValue(TEXT("HeadFade"), static_cast<float>(1.2 * FMath::Pow(CapScale, 0.8)));
	}
	else
	{
		Slid(TEXT("FoamA"), 160.0, 0.0, 0.8, Caps);
		Slid(TEXT("FoamB"), 190.0, 5.0, 1.0, Caps);
	}
	Slid(TEXT("FoamShift"), 640.0, 30.0, 0.3, 4.0);
	Made->SetScalarParameterValue(TEXT("FoamNear"), static_cast<float>(400.0 * WorldPerMetre));
	Made->SetScalarParameterValue(TEXT("FoamSpan"), static_cast<float>(1100.0 * WorldPerMetre));
	Made->SetScalarParameterValue(TEXT("FoamFadeFrom"), static_cast<float>(4000.0 * WorldPerMetre));
	Made->SetScalarParameterValue(TEXT("FoamFadeSpan"), static_cast<float>(6000.0 * WorldPerMetre));
	// The surf's sections: the waves picture's slow unevenness and swell, 520 m to it, coming in at 2 m a second.
	Slid(TEXT("SurfRead"), 520.0, 0.0, 2.0, 0.9 * FMath::Min(Caps, 1.2));
	// The coral heads on a reef flat or in a lagoon: the waves picture's slow unevenness, 900 m to it, lying still.
	Slid(TEXT("CoralRead"), 900.0, 0.0, 0.0, 1.0);
	// The shore (SeaFace::MakeShore), from the stage's land, reef and works, worked out once each time the stage is
	// raised (half a second or so). Where the land is not drawn, the open sea everywhere. Where each point of the sea
	// and the shallows falls on it goes with the point itself (ShoreAt, their first texture coordinate, laid in
	// BuildSea and BuildGround), worked out here in doubles: on the Mac the material's own reckoning from the world's
	// position put Pearl Harbor's lochs on the open sea.
	std::vector<SeaFace::Part> Hard;
	if (bShore)
	{
		for (const FMeshPart& Part : Parts)
		{
			if (Part.Name != TEXT("land") && Part.Name != TEXT("reef") && Part.Name != TEXT("works"))
			{
				continue;
			}
			SeaFace::Part& Into = Hard.emplace_back();
			Into.X.reserve(Part.Points.Num());
			Into.Y.reserve(Part.Points.Num());
			for (const FVector& Point : Part.Points)
			{
				Into.X.push_back(Point.X);
				Into.Y.push_back(Point.Y);
			}
			Into.Triangles.assign(Part.Triangles.GetData(), Part.Triangles.GetData() + Part.Triangles.Num());
		}
	}
	const double Began = FPlatformTime::Seconds();
	const SeaFace::Shore Shore = SeaFace::MakeShore(Hard, 70.0);
	TArray<FColor> ShorePixels;
	ShorePixels.SetNumUninitialized(Shore.Size * Shore.Size);
	for (int32 K = 0; K < ShorePixels.Num(); ++K)
	{
		ShorePixels[K] = FColor(Shore.Pixels[K * 4], Shore.Pixels[K * 4 + 1], Shore.Pixels[K * 4 + 2], Shore.Pixels[K * 4 + 3]);
	}
	SeaShore = CampaignTextures::Create(Shore.Size, Shore.Size, ShorePixels, false, false, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("StageSeaShore")));
	Made->SetTextureParameterValue(TEXT("Shore"), SeaShore);
	ShoreWest = Shore.West;
	ShoreSouth = Shore.South;
	ShoreSpan = FMath::Max(Shore.Span, 1.0);
	UE_LOG(LogTheater, Display, TEXT("Stage: the sea's shore picture, %d a side over %.1f km, worked out in %.0f ms."), Shore.Size, Shore.Span / 1000.0,
		(FPlatformTime::Seconds() - Began) * 1000.0);
	return Made;
}

void AAirStage::BuildSea()
{
	// The open sea, under the island and its painted shallows. Round the battle, 48 km a side, it is a grid of 250 m
	// squares whose colour wanders in patches drawn out along the trade wind (cat's-paws and slicks) and whose
	// surface tilts a few degrees, so the sun's path on the water breaks into glitter; past it, one plain sheet to
	// far beyond every edge. (The art director's note on the first Mac run: over open water the picture showed haze,
	// "no sea".)
	if (Effects)
	{
		Effects->SetLampShine(0.0f); // (no broken white line on the water under a burning ship)
	}
	auto Sheet = [this]
	{
		UTheaterStillMesh* Made = UTheaterStillMesh::Make(this, TEXT("StageSea"));
		Made->SetupAttachment(Root);
		Made->bUseAsyncCooking = false;
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCastShadow(false);
		Made->RegisterComponent();
		return Made;
	};
	SeaSheets.Reset();
	SeaShallows.Reset();
	bSeaEye = false; // (nobody has told yet where this sea is seen from)
	bSeaInkTold = true;
	SeaPlainNow = 0;
	const double U = UnitsPerMetre;
	const double Far = PlainSea::Far * U, Inner = PlainSea::Inner * U, Cell = PlainSea::Cell * U; // (200 km, 24 km and 250 m)
	const FVector Middle = BoardToLocal(BoardTarget, 0.0);
	// (the trade wind from about 070, so its streaks run 070 to 250: a true heading, turned into the stage's own axes
	// as the sun's and the hangars' are)
	const double WindYaw = FMath::DegreesToRadians(HeadingToYaw(FMath::DegreesToRadians(SeaDownwind) - StageTurn));
	const FVector2D Along(FMath::Cos(WindYaw), FMath::Sin(WindYaw)), Across(-Along.Y, Along.X);
	auto Height = [&Along, &Across](double X, double Y)
	{
		// (metres; long patches 3 km by 1 km, and smaller ones 1.5 km by 600 m: no smaller than two of the grid's
		// squares across, or the grid draws them as speckle)
		const double A = (X * Along.X + Y * Along.Y), B = (X * Across.X + Y * Across.Y);
		return FMath::PerlinNoise2D(FVector2D(A / 3000.0, B / 1000.0)) + 0.45 * FMath::PerlinNoise2D(FVector2D(A / 1500.0 + 17.3, B / 600.0 - 4.1));
	};
	const FColor Paint = StageParts::SeaPaintUnder(SunElevation);
	const FLinearColor Deep(Paint);
	TArray<FVector> V;
	TArray<FVector> N;
	TArray<FColor> C;
	TArray<FVector2D> OnShore;
	TArray<int32> T;
	// (where a point of the sea, in this actor's frame, falls on the shore picture)
	auto Shored = [this](const FVector& Local)
	{
		const FVector2D Stage = BoardToStage(FVector2D(Local.Y, Local.X) / UnitsPerMetre);
		return ShoreAt(Stage.X, Stage.Y);
	};
	auto Lay = [&V, &T](int32 A, int32 B, int32 D)
	{
		// (each triangle the way round that faces up, as FMiniatureMesh::Face lays them)
		const FVector Facing = (V[B] - V[D]) ^ (V[A] - V[D]);
		T.Append(Facing.Z >= 0.0 ? TArray<int32>{ A, B, D } : TArray<int32>{ A, D, B });
	};
	const int32 Count = FMath::RoundToInt32(2.0 * Inner / Cell);
	for (int32 Row = 0; Row <= Count; ++Row)
	{
		for (int32 Col = 0; Col <= Count; ++Col)
		{
			const double X = -Inner + Col * Cell, Y = -Inner + Row * Cell;
			const double Mx = X / U, My = Y / U;
			// (the patches fade to the plain sea over the grid's last 4 km, so its edge does not show)
			const double Edge = FMath::Clamp((Inner / U - FMath::Max(FMath::Abs(Mx), FMath::Abs(My))) / 4000.0, 0.0, 1.0);
			const double H = Height(Mx, My) * Edge;
			const double Step = 0.5 * Cell / U;
			const double Dx = (Height(Mx + Step, My) - Height(Mx - Step, My)) * Edge / (2.0 * Step);
			const double Dy = (Height(Mx, My + Step) - Height(Mx, My - Step)) * Edge / (2.0 * Step);
			// (a tilt of up to some 5 degrees, as before the smaller patches were made broader and their slopes gentler)
			const double Tilt = SeaPatchTilt;
			V.Add(Middle + FVector(X, Y, 0.0));
			OnShore.Add(Shored(V.Last()));
			N.Add(FVector(-Dx * Tilt, -Dy * Tilt, 1.0).GetSafeNormal());
			const float Shade = static_cast<float>(1.0 + 0.11 * H);
			C.Add(FLinearColor(Deep.R * Shade, Deep.G * Shade, Deep.B * Shade * 1.02f).ToFColor(true));
		}
	}
	for (int32 Row = 0; Row < Count; ++Row)
	{
		for (int32 Col = 0; Col < Count; ++Col)
		{
			const int32 A = Row * (Count + 1) + Col, B = A + 1, D = A + Count + 1, E = D + 1;
			Lay(A, B, E);
			Lay(A, E, D);
		}
	}
	// The plain sheet beyond, in four bands round the grid (never under it: two sheets at one height flicker).
	const FVector2D Bands[4][2] = {
		{ FVector2D(-Far, -Far), FVector2D(Far, -Inner) },
		{ FVector2D(-Far, Inner), FVector2D(Far, Far) },
		{ FVector2D(-Far, -Inner), FVector2D(-Inner, Inner) },
		{ FVector2D(Inner, -Inner), FVector2D(Far, Inner) },
	};
	for (const auto& Band : Bands)
	{
		const int32 First = V.Num();
		for (const FVector2D& Corner : { Band[0], FVector2D(Band[1].X, Band[0].Y), Band[1], FVector2D(Band[0].X, Band[1].Y) })
		{
			V.Add(Middle + FVector(Corner.X, Corner.Y, 0.0));
			OnShore.Add(Shored(V.Last()));
			N.Add(FVector::UpVector);
			C.Add(Paint);
		}
		Lay(First, First + 1, First + 2);
		Lay(First, First + 2, First + 3);
	}
	auto Laid = [&](const PlainSea::Piece& Lies)
	{
		UTheaterStillMesh* Sea = Sheet();
		Sea->CreateMeshSection(0, V, T, N, OnShore, C, TArray<FProcMeshTangent>(), false);
		Sea->SetMaterial(0, SeaInk);
		StillMeshes.Add(Sea);
		FSeaSheet& One = SeaSheets.AddDefaulted_GetRef();
		One.Mesh = Sea;
		One.Lies = Lies;
	};
	// (tc.Speed.PlainSea 2: an air battle's sea in blocks, so that those too far off for a whitecap can leave them out)
	bSeaInBlocks = TheaterSpeed::PlainSea() >= 2 && SeaMoves() && !SeaMirrors();
	SeaMiddle = Middle;
	if (!bSeaInBlocks)
	{
		Laid(PlainSea::Piece());
		return;
	}
	// The same squares, each with the points it has above, and the same plain sheet cut on the lines between them.
	const TArray<FVector> GridV = V, GridN = N;
	const TArray<FVector2D> GridShore = OnShore;
	const TArray<FColor> GridC = C;
	for (const PlainSea::Piece& Lies : PlainSea::Cut())
	{
		V.Reset();
		N.Reset();
		C.Reset();
		OnShore.Reset();
		T.Reset();
		for (int32 Row = 0; Lies.Many > 0 && Row <= Lies.Many; ++Row)
		{
			for (int32 Col = 0; Col <= Lies.Many; ++Col)
			{
				const int32 From = (Lies.Row + Row) * (Count + 1) + Lies.Col + Col;
				V.Add(GridV[From]);
				N.Add(GridN[From]);
				C.Add(GridC[From]);
				OnShore.Add(GridShore[From]);
			}
		}
		for (int32 Row = 0; Row < Lies.Many; ++Row)
		{
			for (int32 Col = 0; Col < Lies.Many; ++Col)
			{
				const int32 A = Row * (Lies.Many + 1) + Col, B = A + 1, D = A + Lies.Many + 1, E = D + 1;
				Lay(A, B, E);
				Lay(A, E, D);
			}
		}
		if (Lies.Many == 0)
		{
			for (const FVector2D& Corner : { FVector2D(Lies.West, Lies.South), FVector2D(Lies.East, Lies.South), FVector2D(Lies.East, Lies.North), FVector2D(Lies.West, Lies.North) })
			{
				V.Add(Middle + FVector(Corner.X * U, Corner.Y * U, 0.0));
				OnShore.Add(Shored(V.Last()));
				N.Add(FVector::UpVector);
				C.Add(Paint);
			}
			Lay(0, 1, 2);
			Lay(0, 2, 3);
		}
		Laid(Lies);
	}
}

void AAirStage::ShowSea(bool bShown)
{
	for (const FSeaSheet& One : SeaSheets)
	{
		if (UTheaterStillMesh* Sea = One.Mesh.Get(); Sea && Sea->IsVisible() != bShown)
		{
			Sea->SetVisibility(bShown);
		}
	}
}

bool AAirStage::SeaMoves() const
{
	const UMaterialInterface* Paint = SeaInk ? SeaInk->GetBaseMaterial() : nullptr;
	return Paint && Paint->GetName() == TEXT("M_StageSea");
}

bool AAirStage::SeaMirrors() const
{
	return SeaInk && SeaInk->K2_GetScalarParameterValue(TEXT("SkyReflect")) > 0.0f;
}

void AAirStage::SeaSeenFrom(const FVector& Eye, double LensDegrees, double Aspect)
{
	bSeaEye = true;
	SeaEyeAt = Eye;
	SeaEyeLens = LensDegrees;
	SeaEyeAspect = Aspect;
	DressSea();
}

void AAirStage::CopySeaInk()
{
	// (a sea with no land in it has a shore's picture of one point, open sea: SeaFace::Shore)
	const bool bShored = SeaShore && SeaShore->GetSizeX() > 1;
	const PlainSea::Form Form = SeaMoves() ? PlainSea::FormOf(SeaMirrors(), bShored) : PlainSea::Form();
	auto Made = [this](const char* Name, UMaterialInstanceDynamic* Had) -> UMaterialInstanceDynamic*
	{
		if (!Name)
		{
			return nullptr;
		}
		const FString Named(ANSI_TO_TCHAR(Name));
		UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Materials/%s.%s"), *Named, *Named), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Paint)
		{
			UE_LOG(LogTheater, Warning, TEXT("Stage: /Game/Campaign/Materials/%s is missing (run Tools/build_content.sh): the sea keeps its whole paint there, the same to see and slower."), *Named);
			return nullptr;
		}
		UMaterialInstanceDynamic* Ink = Had && Had->Parent == Paint ? Had : UMaterialInstanceDynamic::Create(Paint, this);
		Ink->CopyParameterOverrides(SeaInk);
		return Ink;
	};
	SeaPlainInk = Made(Form.Near, SeaPlainInk);
	SeaPlainFarInk = Made(Form.Beyond, SeaPlainFarInk);
	auto Number = [this](const TCHAR* Name) { return static_cast<double>(SeaInk->K2_GetScalarParameterValue(Name)); };
	SeaFadeEnd = SeaPlainFarInk ? PlainSea::FadeEnd(Number(TEXT("FoamFadeFrom")), Number(TEXT("FoamFadeSpan")), Number(TEXT("FoamNear")), Number(TEXT("FoamSpan"))) : 0.0;
	UE_LOG(LogTheater, Display, TEXT("Stage: the sea without the paint that never shows (tc.Speed.PlainSea %d): %s near, %s where no whitecap is left, past %.1f km; %d sheets."), TheaterSpeed::PlainSea(),
		SeaPlainInk ? *SeaPlainInk->Parent->GetName() : TEXT("the whole paint"), SeaPlainFarInk && bSeaInBlocks ? *SeaPlainFarInk->Parent->GetName() : TEXT("the same"),
		SeaFadeEnd / (1000.0 * UnitsPerMetre * FMath::Max(GetActorScale3D().X, 0.0001)), SeaSheets.Num());
}

void AAirStage::DressSea()
{
	const int32 Plain = TheaterSpeed::PlainSea();
	if ((Plain <= 0 && SeaPlainNow <= 0) || !SeaInk)
	{
		return; // (as it comes: every sheet in the ink it was laid with)
	}
	SeaPlainNow = FMath::Max(Plain, 0);
	if (Plain > 0 && bSeaInkTold)
	{
		bSeaInkTold = false;
		CopySeaInk();
	}
	UMaterialInstanceDynamic* const Near = Plain > 0 && SeaPlainInk ? SeaPlainInk.Get() : SeaInk.Get();
	// Which blocks no whitecap can be seen on, by where the eye stands in this very picture (all of it in the sea's own metres).
	const double WorldPerMetre = UnitsPerMetre * FMath::Max(GetActorScale3D().X, 0.0001);
	const bool bAsk = Plain >= 2 && bSeaInBlocks && bSeaEye && SeaPlainFarInk && SeaFadeEnd > 0.0;
	const double Reaches = PlainSea::Reach(SeaFadeEnd / WorldPerMetre, SeaEyeLens, SeaEyeAspect);
	const FVector From = (GetActorTransform().InverseTransformPosition(SeaEyeAt) - SeaMiddle) / UnitsPerMetre;
	for (FSeaSheet& One : SeaSheets)
	{
		One.bFar = bAsk && PlainSea::IsFar(PlainSea::Off(One.Lies, From.X, From.Y, From.Z), Reaches, One.bFar);
		UMaterialInstanceDynamic* const Ink = One.bFar ? SeaPlainFarInk.Get() : Near;
		if (UTheaterStillMesh* Sea = One.Mesh.Get(); Sea && Sea->GetMaterial(0) != Ink)
		{
			Sea->SetMaterial(0, Ink);
		}
	}
	for (const TWeakObjectPtr<UTheaterStillMesh>& Shallow : SeaShallows)
	{
		if (UTheaterStillMesh* Mesh = Shallow.Get(); Mesh && Mesh->GetMaterial(0) != Near)
		{
			Mesh->SetMaterial(0, Near);
		}
	}
}

void AAirStage::BuildGround()
{
	if (StageKey == TEXT("harbour"))
	{
		return; // (the board's own country, painted and laid by the scene: AAirBattle::LayLand)
	}
	// The ground as painted (AirGround, the same code the cloud test runs): the grass varied and here and there turned
	// toward red earth, the sand kept to the water's edge, the shallows darkening into the sea's own paint, the runways
	// lifted clear of the land. (The file's names are plain letters: copied across one by one.)
	auto Plain = [](const FString& Text)
	{
		std::string Out;
		Out.reserve(static_cast<size_t>(Text.Len()));
		for (int32 K = 0; K < Text.Len(); ++K)
		{
			Out.push_back(static_cast<char>(Text[K]));
		}
		return Out;
	};
	std::vector<AirGround::Part> Given;
	Given.reserve(static_cast<size_t>(Parts.Num()));
	for (const FMeshPart& Part : Parts)
	{
		AirGround::Part& Into = Given.emplace_back();
		Into.Name = Plain(Part.Name);
		Into.X.reserve(static_cast<size_t>(Part.Points.Num()));
		Into.Y.reserve(static_cast<size_t>(Part.Points.Num()));
		Into.Z.reserve(static_cast<size_t>(Part.Points.Num()));
		for (const FVector& Point : Part.Points)
		{
			Into.X.push_back(Point.X);
			Into.Y.push_back(Point.Y);
			Into.Z.push_back(Point.Z);
		}
		Into.Paints.assign(Part.Paints.GetData(), Part.Paints.GetData() + Part.Paints.Num());
		Into.Tris.assign(Part.Triangles.GetData(), Part.Triangles.GetData() + Part.Triangles.Num());
	}
	std::vector<std::string> Names;
	std::vector<AirGround::Rgb8> Colours;
	for (int32 K = 0; K < Palette.Num(); ++K)
	{
		Names.push_back(PaletteNames.IsValidIndex(K) ? Plain(PaletteNames[K]) : std::string());
		Colours.push_back({ Palette[K].R, Palette[K].G, Palette[K].B });
	}
	const FColor SeaNow = StageParts::SeaPaintUnder(SunElevation);
	AirGround::Tally Count;
	// (split finer within 4 km of the battle's aim, so the mottle and the shallows' fade show no fans there)
	AirGround::Focus Near;
	Near.X = StageAim.X;
	Near.Y = StageAim.Y;
	Near.Radius = 4000.0;
	std::vector<AirGround::Drawn> Painted = AirGround::Paint(Given, Names, Colours, { SeaNow.R, SeaNow.G, SeaNow.B }, &Count, Near);
	UE_LOG(LogTheater, Display, TEXT("Stage: the ground painted, %d points laid near the battle, %d sand points laid, shallows %d faded and %d kept%s, %d sheltered shore points, %d earth, %d runway points lifted."),
		Count.Refined, Count.SandSplit, Count.ShoreFaded, Count.ShoreKept, Count.bLagoon ? TEXT(" (a lagoon: the edge kept)") : TEXT(""), Count.Sheltered, Count.Earth, Count.RunwayRaised);
	// (each runway in a mesh of its own, so that ShowRunwayBy can leave one out under the take-off's field; and the land kept
	// as it is drawn, for that field's own ground: AIR-SCENE.md item 142)
	Land.reset();
	RunwayMeshes.Reset();
	RunwayMeshes.SetNum(Runways.Num());
	std::vector<AirGround::Drawn> Strips;
	for (AirGround::Drawn& Part : Painted)
	{
		if (Part.Name == "land")
		{
			Land = std::make_shared<const AirGround::Drawn>(Part);
		}
		else if (Part.Name == "works")
		{
			std::vector<std::pair<double, double>> Middles;
			for (const FStageRunway& Runway : Runways)
			{
				Middles.emplace_back(Runway.At.X, Runway.At.Y);
			}
			const auto Named = std::find(Names.begin(), Names.end(), std::string("runway"));
			if (Named != Names.end())
			{
				Strips = AirGround::TakePaint(Part, Colours[static_cast<size_t>(Named - Names.begin())], "runway", Middles);
			}
		}
	}
	const size_t FirstStrip = Painted.size();
	Painted.insert(Painted.end(), Strips.begin(), Strips.end());

	for (size_t Place = 0; Place < Painted.size(); ++Place)
	{
		const AirGround::Drawn& Part = Painted[Place];
		const FString PartName(Part.Name.c_str());
		const bool bStrip = Place >= FirstStrip;
		if (bStrip && Part.Tris.empty())
		{
			continue; // (a runway the file names and does not draw)
		}
		UTheaterStillMesh* Mesh = UTheaterStillMesh::Make(this, *(TEXT("Stage_") + PartName));
		Mesh->SetupAttachment(Root);
		Mesh->bUseAsyncCooking = false;
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// (the hills and the works cast shadows; what is painted on the water does not)
		Mesh->SetCastShadow(PartName == TEXT("land") || PartName == TEXT("works") || bStrip);
		Mesh->RegisterComponent();
		const int32 Points = static_cast<int32>(FMath::Min(Part.X.size(), Part.Colours.size()));
		// (the shallows and the reef wear the moving sea, which reads the shore picture where each point falls on it)
		const bool bWater = PartName == TEXT("shallows") || PartName == TEXT("reef");
		TArray<FVector> V;
		TArray<FColor> C;
		TArray<FVector2D> OnShore;
		V.Reserve(Points);
		C.Reserve(Points);
		for (int32 K = 0; K < Points; ++K)
		{
			const size_t I = static_cast<size_t>(K);
			V.Add(StageToLocal(FVector(Part.X[I], Part.Y[I], Part.Z[I])));
			C.Add(FColor(Part.Colours[I].R, Part.Colours[I].G, Part.Colours[I].B));
			if (bWater)
			{
				OnShore.Add(ShoreAt(Part.X[I], Part.Y[I]));
			}
		}
		TArray<FVector> N;
		N.Init(FVector::ZeroVector, V.Num());
		TArray<int32> T;
		T.Reserve(static_cast<int32>(Part.Tris.size()));
		for (size_t K = 0; K + 2 < Part.Tris.size(); K += 3)
		{
			const int32 A = Part.Tris[K], B = Part.Tris[K + 1], D = Part.Tris[K + 2];
			if (!V.IsValidIndex(A) || !V.IsValidIndex(B) || !V.IsValidIndex(D))
			{
				continue;
			}
			const FVector Facing = (V[B] - V[D]) ^ (V[A] - V[D]);
			const double Size = Facing.Size();
			if (Size <= UE_DOUBLE_SMALL_NUMBER)
			{
				continue;
			}
			if (FMath::Abs(Facing.Z) < 0.2 * Size)
			{
				// A wall (a pier's side): laid both ways round, so it shows from either side.
				T.Append({ A, B, D, A, D, B });
				continue;
			}
			// (the side that faces up is the side drawn: FMiniatureMesh::Face's rule)
			const FVector Up = Facing.Z >= 0.0 ? Facing : -Facing;
			T.Append(Facing.Z >= 0.0 ? TArray<int32>{ A, B, D } : TArray<int32>{ A, D, B });
			N[A] += Up;
			N[B] += Up;
			N[D] += Up;
		}
		for (FVector& Normal : N)
		{
			Normal = Normal.IsNearlyZero() ? FVector::UpVector : Normal.GetSafeNormal();
		}
		Mesh->CreateMeshSection(0, V, T, N, OnShore, C, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, bWater ? WaterInk : GroundInk);
		StillMeshes.Add(Mesh);
		if (bWater && WaterInk == SeaInk)
		{
			SeaShallows.Add(Mesh);
		}
		if (bStrip)
		{
			RunwayMeshes[static_cast<int32>(Place - FirstStrip)] = Mesh;
		}
	}
}

TArray<FStageRunway> AAirStage::RunwaysOnBoard() const
{
	TArray<FStageRunway> Out = Runways;
	for (FStageRunway& Runway : Out)
	{
		Runway.At = StageToBoard(Runway.At);
		Runway.Heading -= StageTurn;
	}
	return Out;
}

void AAirStage::ShowRunwayBy(double X, double Y, bool bShown)
{
	int32 Nearest = INDEX_NONE;
	double Off = 0.0;
	for (int32 K = 0; K < Runways.Num(); ++K)
	{
		const double Far = FVector2D::Distance(StageToBoard(Runways[K].At), FVector2D(X, Y));
		if (Nearest == INDEX_NONE || Far < Off)
		{
			Nearest = K;
			Off = Far;
		}
	}
	// (within half its length of the middle: else the point is by none of them)
	if (Nearest == INDEX_NONE || Off > 0.5 * Runways[Nearest].Long || !RunwayMeshes.IsValidIndex(Nearest))
	{
		return;
	}
	if (UTheaterStillMesh* Mesh = RunwayMeshes[Nearest].Get())
	{
		Mesh->SetVisibility(bShown);
	}
}

void AAirStage::BuildWorks()
{
	// The oil tanks, the hangars, the yard's blocks and the palms: built with the miniature kit, in one mesh.
	const double U = UnitsPerMetre;
	FMiniatureMesh Model;
	const FLinearColor Concrete = StageKey == TEXT("harbour") ? StageParts::QuayPaint : StageParts::ConcretePaint;
	const FLinearColor Oil = StageKey == TEXT("harbour") ? StageParts::DullTankPaint : StageParts::TankPaint;
	for (const TArray<double>& Tank : Tanks)
	{
		if (Tank.Num() < 5)
		{
			continue;
		}
		const FVector Foot = StageToLocal(FVector(Tank[0], Tank[1], Tank[2]));
		Model.Pillar(Foot, Tank[3] * U, Tank[3] * U, Tank[4] * U, Oil, 20);
		Model.Disc(Foot + FVector(0.0, 0.0, Tank[4] * U), FVector::UpVector, Tank[3] * U, Oil, 20);
	}
	for (const TArray<double>& Hangar : Hangars)
	{
		if (Hangar.Num() < 7)
		{
			continue;
		}
		// x, y, ground, length along the runway, width, height, the runway's compass heading
		const FVector Foot = StageToLocal(FVector(Hangar[0], Hangar[1], Hangar[2]));
		const double Yaw = HeadingToYaw(FMath::DegreesToRadians(Hangar[6]) - StageTurn);
		Model.Box(Foot + FVector(0.0, 0.0, Hangar[5] * 0.4 * U), FVector(Hangar[3], Hangar[4], Hangar[5] * 0.8) * U, StageParts::HangarPaint, Yaw);
		Model.Box(Foot + FVector(0.0, 0.0, Hangar[5] * 0.9 * U), FVector(Hangar[3], Hangar[4] * 0.8, Hangar[5] * 0.2) * U, StageParts::RoofPaint, Yaw);
	}
	for (const TArray<double>& Block : Yard)
	{
		if (Block.Num() < 8)
		{
			continue;
		}
		// The historian's 1941 yard (tools/stages/yard.py): x, y, ground, length, width, height, the length's compass
		// heading, kind. The ground is the highest land under the block, and each piece goes 4.5 m down, so the land
		// falling away under it (3.4 m at most at Pearl Harbor) leaves no gap (the cloud pre-check on round 6).
		const FVector Foot = StageToLocal(FVector(Block[0], Block[1], Block[2]));
		const double Yaw = HeadingToYaw(FMath::DegreesToRadians(Block[6]) - StageTurn);
		const double Long = Block[3], Wide = Block[4], High = Block[5];
		const FQuat Turned = FQuat(FRotator(0.0, Yaw, 0.0));
		const FVector Along = Turned.RotateVector(FVector::ForwardVector), Across = Turned.RotateVector(FVector::RightVector);
		// (a box from Low to Top metres about the ground, Ahead along the length and Aside across it)
		auto Slab = [&Model, &Foot, &Along, &Across, Yaw, U](double Ahead, double Aside, double Length, double Width, double Low, double Top, const FLinearColor& Paint)
		{
			Model.Box(Foot + (Along * Ahead + Across * Aside) * U + FVector(0.0, 0.0, (Low + Top) * 0.5 * U), FVector(Length, Width, Top - Low) * U, Paint, Yaw);
		};
		// (a paved top 0.3 m up as slabs some 10 m square, each its own shade of worn concrete, over a box 5 cm lower:
		// the art director's fourth note of 17:45Z; AirGround::Paving, which the cloud test draws too)
		auto Paved = [this, &Model, &Block, &Slab, &Concrete](double PadLong, double PadWide)
		{
			Slab(0.0, 0.0, PadLong, PadWide, StageParts::YardSkirt, 0.25, Concrete);
			const FColor Grey = Concrete.ToFColor(true);
			const double Compass = FMath::DegreesToRadians(Block[6]);
			const FVector2D LengthWay(FMath::Sin(Compass), FMath::Cos(Compass)), WidthWay(FMath::Cos(Compass), -FMath::Sin(Compass));
			const double PavedAt = Block[2] + 0.3;
			for (const AirGround::Panel& Square : AirGround::Paving(Block[0], Block[1], PadLong, PadWide, Block[6], { Grey.R, Grey.G, Grey.B }))
			{
				const FVector2D Middle(Square.X, Square.Y), HalfLong = LengthWay * (Square.Long * 0.5), HalfWide = WidthWay * (Square.Wide * 0.5);
				const FVector P0 = StageToLocal(FVector(Middle - HalfLong - HalfWide, PavedAt)), P1 = StageToLocal(FVector(Middle + HalfLong - HalfWide, PavedAt));
				const FVector P2 = StageToLocal(FVector(Middle + HalfLong + HalfWide, PavedAt)), P3 = StageToLocal(FVector(Middle - HalfLong + HalfWide, PavedAt));
				Model.Quad(P0, P1, P2, P3, FVector::UpVector, FColor(Square.Colour.R, Square.Colour.G, Square.Colour.B));
			}
		};
		switch (static_cast<int32>(Block[7]))
		{
		case 0: // a shop or a hangar on its pad
			Paved(Long + 24.0, Wide + 24.0);
			if (StageKey == TEXT("harbour"))
			{
				// (a harbour's warehouse: brick or board, a roof of two slopes, a row of loading doors down either side)
				FRandomStream Own(FMath::RoundToInt32(Block[0] * 5.0 + Block[1] * 3.0));
				const int32 Look = Own.RandRange(0, 3);
				const FColor Wall = StageParts::ShedWalls[Look].ToFColor(true), Roof = StageParts::ShedRoofs[Look].ToFColor(true), Door(0x2B, 0x29, 0x26);
				auto At = [&Foot, &Along, &Across, U](double Ahead, double Aside, double Up) { return Foot + (Along * Ahead + Across * Aside + FVector(0.0, 0.0, Up)) * U; };
				const double Eaves = High * 0.62, HalfLong = Long * 0.5, HalfWide = Wide * 0.5;
				Slab(0.0, 0.0, Long, Wide, -1.0, Eaves, StageParts::ShedWalls[Look]);
				for (const double Side : { -1.0, 1.0 })
				{
					Model.Quad(At(-HalfLong - 0.6, Side * (HalfWide + 0.8), Eaves - 0.2), At(HalfLong + 0.6, Side * (HalfWide + 0.8), Eaves - 0.2), At(HalfLong + 0.6, 0.0, High), At(-HalfLong - 0.6, 0.0, High),
						Across * Side * (High - Eaves) + FVector(0.0, 0.0, HalfWide), Roof);
					Model.Quad(At(Side * HalfLong, -HalfWide, Eaves), At(Side * HalfLong, HalfWide, Eaves), At(Side * HalfLong, 0.0, High), At(Side * HalfLong, 0.0, High), Along * Side, Wall);
					const int32 Doors = FMath::Max(2, FMath::FloorToInt32(Long / 13.0));
					for (int32 K = 0; K < Doors; ++K)
					{
						const double Middle = Long * ((K + 0.5) / Doors - 0.5), Tall = FMath::Min(4.6, Eaves * 0.75), Out = Side * (HalfWide + 0.08);
						Model.Quad(At(Middle - 2.4, Out, 0.3), At(Middle + 2.4, Out, 0.3), At(Middle + 2.4, Out, Tall), At(Middle - 2.4, Out, Tall), Across * Side, Door);
					}
				}
				break;
			}
			Slab(0.0, 0.0, Long, Wide, -1.0, High * 0.8, StageParts::HangarPaint);
			Slab(0.0, 0.0, Long, Wide * 0.8, High * 0.8, High, StageParts::RoofPaint);
			break;
		case 1: // a dry dock, drained: its floor dark inside the coping, the caisson the end on the heading's side
			Slab(0.0, 0.0, Long - 20.0, Wide - 15.0, StageParts::YardSkirt, 0.2, StageParts::DockFloorPaint);
			Slab(-(Long * 0.5 - 5.0), 0.0, 10.0, Wide, StageParts::YardSkirt, 0.6, Concrete);
			Slab(Long * 0.5 - 5.0, 0.0, 10.0, Wide, StageParts::YardSkirt, 0.8, StageParts::DockSteelPaint);
			Slab(0.0, -(Wide * 0.5 - 3.75), Long - 20.0, 7.5, StageParts::YardSkirt, 0.6, Concrete);
			Slab(0.0, Wide * 0.5 - 3.75, Long - 20.0, 7.5, StageParts::YardSkirt, 0.6, Concrete);
			break;
		case 2: // a paved apron
			Paved(Long, Wide);
			break;
		case 3: // a floating dry dock: the pontoon awash, the wing walls either side
			Slab(0.0, 0.0, Long, Wide, -2.0, 1.5, StageParts::DockSteelPaint);
			Slab(0.0, -(Wide * 0.5 - 1.5), Long, 3.0, 1.5, FMath::Max(High, 2.0), StageParts::DockSteelPaint);
			Slab(0.0, Wide * 0.5 - 1.5, Long, 3.0, 1.5, FMath::Max(High, 2.0), StageParts::DockSteelPaint);
			break;
		case 4: // a mooring quay standing in the water, its top the height above the sea
			Slab(0.0, 0.0, Long, Wide, -0.5, FMath::Max(High, 0.5), Concrete);
			break;
		case StageParts::Mole: // (5 to 7, item 216: a harbour's own.) A breakwater: tipped rock down both sides and round its ends, a paved way along the top
			// (its stones are AirShore's, so the cloud's test and pictures lay the same)
			for (const AirShore::Stone& Stone : AirShore::Tipped(std::vector<double>(Block.GetData(), Block.GetData() + Block.Num())))
			{
				const FVector A = StageToLocal(FVector(Stone.At[0][0], Stone.At[0][1], Stone.At[0][2])), B = StageToLocal(FVector(Stone.At[1][0], Stone.At[1][1], Stone.At[1][2]));
				const FVector C = StageToLocal(FVector(Stone.At[2][0], Stone.At[2][1], Stone.At[2][2]));
				FVector Out = ((B - A) ^ (C - A)).GetSafeNormal();
				Out = Out.Z < 0.0 ? -Out : Out;
				const FColor Rock(static_cast<uint8>(Stone.Paint >> 16), static_cast<uint8>(Stone.Paint >> 8), static_cast<uint8>(Stone.Paint));
				const int32 IA = Model.Add(A, Out, Rock), IB = Model.Add(B, Out, Rock), IC = Model.Add(C, Out, Rock);
				Model.Face(IA, IB, IC, Out);
			}
			break;
		case StageParts::Crane: // a crane on its four legs astride the quay's rails, its jib over the water
		{
			auto At = [&Foot, &Along, &Across, U](double Ahead, double Aside, double Up) { return Foot + (Along * Ahead + Across * Aside + FVector(0.0, 0.0, Up)) * U; };
			const double Half = Long * 0.5, Waist = High * 0.42;
			for (const double Ahead : { -Half, Half })
			{
				for (const double Aside : { -Wide * 0.5, Wide * 0.5 })
				{
					Model.Limb(At(Ahead, Aside, 0.0), At(Ahead * 0.55, Aside * 0.55, Waist), 0.55 * U, 0.45 * U, StageParts::CranePaint, 4);
				}
			}
			Slab(0.0, 0.0, Long * 0.7, Wide * 0.7, Waist - 0.4, Waist + 0.6, StageParts::CranePaint);
			Slab(0.0, 0.0, Long * 0.45, Wide * 0.4, Waist + 0.6, Waist + 4.6, StageParts::ShedWalls[2]);
			// (each stands turned its own way, its jib up and out)
			FRandomStream Turns(FMath::RoundToInt32(Block[0] + Block[1] * 5.0));
			const double Swing = FMath::DegreesToRadians(Turns.FRandRange(-60.0f, 60.0f)), Reach = High * 0.75;
			Model.Limb(At(0.0, 0.0, Waist + 2.0), At(FMath::Sin(Swing) * Reach, -FMath::Cos(Swing) * Reach, High), 0.8 * U, 0.3 * U, StageParts::CranePaint, 4);
			Model.Limb(At(0.0, 0.0, Waist + 8.0), At(FMath::Sin(Swing) * Reach, -FMath::Cos(Swing) * Reach, High), 0.12 * U, 0.12 * U, StageParts::CranePaint, 3);
			break;
		}
		case StageParts::Light: // a harbour light on a breakwater's head
			Model.Pillar(Foot, Wide * 0.42 * U, Wide * 0.28 * U, High * 0.78 * U, StageParts::LightPaint, 10);
			Model.Pillar(Foot + FVector(0.0, 0.0, High * 0.78 * U), Wide * 0.4 * U, Wide * 0.4 * U, High * 0.03 * U, StageParts::CranePaint, 10);
			Model.Pillar(Foot + FVector(0.0, 0.0, High * 0.81 * U), Wide * 0.22 * U, Wide * 0.04 * U, High * 0.19 * U, StageParts::CranePaint, 8);
			break;
		default:
			break;
		}
	}
	if (StageKey == TEXT("harbour"))
	{
		// (what a working quay is covered with: rails, wagons and goods; AirShore::OnTheQuay, which the cloud test draws too)
		std::vector<std::vector<double>> Rows;
		for (const TArray<double>& Block : Yard)
		{
			Rows.emplace_back(Block.GetData(), Block.GetData() + Block.Num());
		}
		for (const AirShore::Load& Load : AirShore::OnTheQuay(Rows))
		{
			const double Yaw = HeadingToYaw(FMath::DegreesToRadians(Load.Heading) - StageTurn);
			const FLinearColor Paint(FColor(static_cast<uint8>(Load.Paint >> 16), static_cast<uint8>(Load.Paint >> 8), static_cast<uint8>(Load.Paint)));
			Model.Box(StageToLocal(FVector(Load.X, Load.Y, (Load.Low + Load.Top) * 0.5)), FVector(Load.Long, Load.Wide, Load.Top - Load.Low) * U, Paint, Yaw);
		}
	}
	FRandomStream Lean(Palms.Num());
	for (const TArray<double>& Palm : Palms)
	{
		if (Palm.Num() < 4)
		{
			continue;
		}
		const FVector Foot = StageToLocal(FVector(Palm[0], Palm[1], Palm[2]));
		const double High = Palm[3], Turn = Lean.FRandRange(0.0f, 360.0f);
		// (the Asia thread's coconut palms where they are among the game's models, far detail: 375 triangles each;
		// young 12.5 m, grown 19.5 m, tall shore palms 25 m, each scaled 0.85 to 1.15 to the height asked)
		const TCHAR* Kind = High < 16.0 ? TEXT("CoconutPalmYoung") : High < 22.0 ? TEXT("CoconutPalm") : TEXT("CoconutPalmTall");
		const double Grown = High < 16.0 ? 12.5 : High < 22.0 ? 19.5 : 25.0;
		if (Model.Sculpted(Kind, FString(), Foot, U * FMath::Clamp(High / Grown, 0.85, 1.15), Turn, true))
		{
			continue;
		}
		const FVector Way = FRotator(0.0, Turn, 0.0).Vector();
		const FVector Top = Foot + Way * (High * 0.12 * U) + FVector(0.0, 0.0, High * U);
		Model.Limb(Foot, Top, 0.24 * U, 0.16 * U, StageParts::TrunkPaint, 6);
		for (int32 K = 0; K < 7; ++K)
		{
			const FVector Out = FRotator(0.0, Turn + K * 360.0 / 7.0, 0.0).Vector();
			Model.Limb(Top, Top + Out * (High * 0.28 * U) - FVector(0.0, 0.0, High * 0.12 * U), 0.5 * U, 0.08 * U, StageParts::FrondPaint, 4);
		}
	}
	if (Model.Vertices.Num() == 0)
	{
		return;
	}
	UTheaterStillMesh* Mesh = UTheaterStillMesh::Make(this, TEXT("StageWorks"));
	Mesh->SetupAttachment(Root);
	Mesh->bUseAsyncCooking = false;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(true);
	Mesh->RegisterComponent();
	Mesh->CreateMeshSection(0, Model.Vertices, Model.Triangles, Model.Normals, TArray<FVector2D>(), Model.Colors, TArray<FProcMeshTangent>(), false);
	Mesh->SetMaterial(0, GroundInk);
	StillMeshes.Add(Mesh);
}

// ---------------------------------------------------------------------------------------------------------------
// The ships.

void AAirStage::SetShipPaint(const ShipPaintCore::Options& Given, float FirstLookWear)
{
	ShipPaint = Given;
	if (!SteelInk)
	{
		return;
	}
	// (Battle/ShipPaintCore's SteelOf, and only what it gives: with every switch off, nothing. The material lifts what faces
	// the sky only where its Wear is on, so the Wear is set whenever a top light is asked: the skin's first look, whose blot
	// mottle lies seven metres across on the ship's own metres where the map's pieces take theirs in the table's measure; or,
	// with the light alone, a Wear too small for its mottle to be seen. The TopLight set is the light asked over that Wear,
	// so the lift is the same either way (1 + the light x the metal), and with the skin and no light it is none, never the
	// material's own 0.26, which the sea has never drawn. The chips are held off, since this material's chip is bare metal,
	// dark and glossy, never the matt dark of rust)
	const ShipPaintCore::Steel SteelSet = ShipPaintCore::SteelOf(Given, FirstLookWear);
	if (SteelSet.TopLight >= 0.0f)
	{
		SteelInk->SetScalarParameterValue(TEXT("TopLight"), SteelSet.TopLight);
	}
	if (SteelSet.Wear > 0.0f)
	{
		SteelInk->SetScalarParameterValue(TEXT("Wear"), SteelSet.Wear);
	}
	if (SteelSet.bBlots)
	{
		SteelInk->SetScalarParameterValue(TEXT("BlotTiling"), 1.0f / (7.0f * static_cast<float>(UnitsPerMetre)));
	}
	if (SteelSet.bChipsOff)
	{
		SteelInk->SetScalarParameterValue(TEXT("ChipAt"), ShipPaintCore::SeaChipAt);
	}
}

void AAirStage::SetShips(const TArray<FStageShip>& Given)
{
	for (const FStageShip& Ship : Given)
	{
		LayShip(Ship);
	}
}

void AAirStage::SetShipsFromView(const TSharedPtr<FJsonObject>& ShipsView)
{
	const TArray<TSharedPtr<FJsonValue>>* Pieces = nullptr;
	if (!ShipsView.IsValid() || !ShipsView->TryGetArrayField(TEXT("pieces"), Pieces))
	{
		return;
	}
	TArray<FStageShip> Given;
	for (const TSharedPtr<FJsonValue>& Item : *Pieces)
	{
		const TSharedPtr<FJsonObject>* Piece = nullptr;
		if (!Item->TryGetObject(Piece))
		{
			continue;
		}
		FStageShip& Ship = Given.AddDefaulted_GetRef();
		(*Piece)->TryGetNumberField(TEXT("id"), Ship.Id);
		(*Piece)->TryGetStringField(TEXT("cls"), Ship.Class);
		(*Piece)->TryGetStringField(TEXT("nat"), Ship.Nation);
		(*Piece)->TryGetStringField(TEXT("name"), Ship.Name); // (null in the view for an unnamed ship: left empty)
		(*Piece)->TryGetNumberField(TEXT("x"), Ship.At.X);
		(*Piece)->TryGetNumberField(TEXT("y"), Ship.At.Y);
		(*Piece)->TryGetNumberField(TEXT("face"), Ship.Face);
		(*Piece)->TryGetBoolField(TEXT("dock"), Ship.bDock);
	}
	SetShips(Given);
}

void AAirStage::LayShip(const FStageShip& Given)
{
	if (const FShip* Going = Ships.Find(Given.Id))
	{
		if (Going->SunkAt >= 0.0 || Going->bGone)
		{
			// (a ship already going down is Advance's to move: laid again she would pop back to the waterline)
			return;
		}
	}
	FShip& Ship = Ships.FindOrAdd(Given.Id);
	Ship.Given = Given;
	{
		// (a ship in a dock stands on its floor, not in the sea under it: the cloud pre-check on round 6)
		const double Floor = DockFloor(BoardToStage(Given.At));
		Ship.Base = BoardToLocal(Given.At, Floor);
		Ship.bDocked = Floor > 0.0;
	}
	// (a model is built with its bow toward -X: turned half round more, the bow lies along her heading)
	Ship.Yaw = HeadingToYaw(Given.Face) + 180.0;
	{
		// In harbour if there is land within two kilometres of her: she settles on the bottom there, and at sea goes down.
		const FVector2D Stage = BoardToStage(Given.At);
		Ship.bHarbour = false;
		const int32 Reach = GridCell > 0.0 ? FMath::CeilToInt(2000.0 / GridCell) : 0;
		const int32 C0 = FMath::FloorToInt((Stage.X - GridE0) / FMath::Max(GridCell, 1.0)), R0 = FMath::FloorToInt((Stage.Y - GridN0) / FMath::Max(GridCell, 1.0));
		for (int32 R = R0 - Reach; R <= R0 + Reach && !Ship.bHarbour; ++R)
		{
			for (int32 C = C0 - Reach; C <= C0 + Reach; ++C)
			{
				if (R >= 0 && C >= 0 && R < GridRows && C < GridCols && GridZ[R * GridCols + C] > 0)
				{
					Ship.bHarbour = true;
					break;
				}
			}
		}
	}
	if (!Ship.Hull && FineShips.IsValid())
	{
		LayFine(Ship); // (none for her: laid below as ever)
	}
	if (!Ship.Hull)
	{
		FMiniatureMesh Model;
		const FString Name = FString(StageParts::KindOf(Given.Class)) + TEXT(":") + Given.Nation;
		if (!StageParts::HullModel(Given, false, UnitsPerMetre, Model, Ship.File, Ship.Stretch, ShipPaint))
		{
			UE_LOG(LogTheater, Warning, TEXT("Stage: no model for %s; ship %d is not drawn."), *Name, Given.Id);
			Ships.Remove(Given.Id);
			return;
		}
		// (the stage's Measure 1 paint, release 1: on the kit's miniature only; the battle modeller's ships carry their own)
		const int32 Repainted = Ship.File.IsEmpty() ? StageParts::InStagePaint(Model, Given.Nation) : 0;
		static bool bRepaintTold = false;
		if (Repainted > 0 && !bRepaintTold)
		{
			bRepaintTold = true;
			UE_LOG(LogTheater, Display, TEXT("Stage: %s in Measure 1, Dark Gray 5-D with her decks Deck Blue 20-B (%d of %d points repainted)."), *Name, Repainted, Model.Colors.Num());
		}
		if (Ship.File.IsEmpty())
		{
			StageParts::FindFunnels(Model, UnitsPerMetre, FunnelsOf.FindOrAdd(Given.Id));
		}
		else
		{
			StageParts::SocketFunnels(Ship.File, Given.Class, Ship.Stretch, UnitsPerMetre, FunnelsOf.FindOrAdd(Given.Id));
		}
		UE_LOG(LogTheater, Log, TEXT("Stage: ship %d (%s:%s) drawn as %s, %d funnels."), Given.Id, *Given.Class, *Given.Nation,
			Ship.File.IsEmpty() ? TEXT("the kit's miniature") : *Ship.File, FunnelsOf[Given.Id].Num());
		FBox Bounds(ForceInit);
		for (const FVector& Point : Model.Vertices)
		{
			Bounds += Point;
		}
		const FVector Size = Bounds.GetSize() / UnitsPerMetre;
		Ship.Long = FMath::Max(Size.X, 10.0);
		Ship.Beam = FMath::Max(Size.Y, 4.0);
		Ship.High = FMath::Max(Bounds.Max.Z / UnitsPerMetre, 3.0);
		UProceduralMeshComponent* Hull = NewObject<UProceduralMeshComponent>(this);
		Hull->SetupAttachment(Root);
		Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Hull->SetCastShadow(true);
		Hull->RegisterComponent();
		// Her guns that train (a boat's deck gun, a merchant's bow and stern guns: the model's turret.A and turret.Y, each
		// with its barrel, turret.A.gun.1): cut out of her model by its parts, to be drawn on their own and laid as the show
		// lays them (TrainGun), the review of 23 November: the gun stood stowed fore and aft while its rounds left it trained.
		// (PartsOf's table is read once a file and not added to while this one is held.)
		const StageParts::FModelParts* Parted = nullptr;
		TArray<int32> GunParts;   // each gun's mount, then its barrel
		TArray<FVector> GunPivots; // their pivots on her (units)
		if (!Ship.File.IsEmpty() && (Given.Class == TEXT("ss") || Given.Class == TEXT("mv")))
		{
			Parted = &StageParts::PartsOf(Ship.File);
			for (const TCHAR* Turret : { TEXT("turret.A"), TEXT("turret.Y") })
			{
				const int32 OnMount = Parted->Find(Turret), OnBarrel = Parted->Find(FString(Turret) + TEXT(".gun.1"));
				if (OnMount != INDEX_NONE && OnBarrel != INDEX_NONE && Parted->Near.Num() == Model.Vertices.Num() && Model.Normals.Num() == Model.Vertices.Num()
					&& Model.Colors.Num() == Model.Vertices.Num())
				{
					GunParts.Append({ OnMount, OnBarrel });
					GunPivots.Append({ Parted->List[OnMount].Pivot * Ship.Stretch * UnitsPerMetre, Parted->List[OnBarrel].Pivot * Ship.Stretch * UnitsPerMetre });
				}
			}
		}
		ShipIce::Glaze(Model, UnitsPerMetre, Frost, Given.Face, Clock); // S6 hook (ship ice): nothing unless the sea battle set a frost (SetFrost); her cut-out guns take her colours
		TArray<int32> HullNear;
		TArray<FMiniatureMesh> GunNear;
		if (GunParts.Num() > 0)
		{
			StageParts::CutParts(Model, Parted->Near, GunParts, GunPivots, HullNear, GunNear);
		}
		Hull->CreateMeshSection(0, Model.Vertices, GunParts.Num() > 0 ? HullNear : Model.Triangles, Model.Normals, TArray<FVector2D>(), Model.Colors, TArray<FProcMeshTangent>(), false);
		Hull->SetMaterial(0, SteelInk);
		// The modeller's lighter model of her beside it (section 1), shown in its place while she is well off (Advance):
		// a destroyer's 18,000 triangles near and 6,000 far, a submarine's 22,000 and 2,300, as the B-17's 23,000 and 7,000.
		Ship.bTwoMeshes = false;
		TArray<FMiniatureMesh> GunFar;
		if (!Ship.File.IsEmpty())
		{
			FMiniatureMesh Far;
			FString FarFile;
			FVector FarStretch;
			if (StageParts::HullModel(Given, true, UnitsPerMetre, Far, FarFile, FarStretch, ShipPaint) && FarFile == Ship.File)
			{
				// (her guns out of the far one too, where it says its points' parts; else it keeps them stowed, and her guns
				// drawn on their own show only near)
				ShipIce::Glaze(Far, UnitsPerMetre, Frost, Given.Face, Clock); // S6 hook (ship ice): her far model as her near
				TArray<int32> HullFar;
				if (GunParts.Num() > 0 && Parted->Far.Num() == Far.Vertices.Num() && Far.Normals.Num() == Far.Vertices.Num() && Far.Colors.Num() == Far.Vertices.Num())
				{
					StageParts::CutParts(Far, Parted->Far, GunParts, GunPivots, HullFar, GunFar);
				}
				Hull->CreateMeshSection(1, Far.Vertices, GunFar.Num() > 0 ? HullFar : Far.Triangles, Far.Normals, TArray<FVector2D>(), Far.Colors, TArray<FProcMeshTangent>(), false);
				Hull->SetMaterial(1, SteelInk);
				Hull->SetMeshSectionVisible(1, false);
				Ship.bTwoMeshes = true;
				Ship.bNearShown = true;
			}
		}
		Ship.Hull = Hull;
		ShipMeshes.Add(Hull);
		// Each gun: its mount on her hull at its pivot, its barrel on the mount at its own (near, and far beside it hidden),
		// laid as the model lies until the show trains it; where it lies stowed (its rest bearing) from its muzzle's socket.
		auto GunMesh = [this](USceneComponent* Holder, const FVector& Pivot, const FMiniatureMesh& NearPart, const FMiniatureMesh* FarPart)
		{
			UProceduralMeshComponent* Piece = NewObject<UProceduralMeshComponent>(this);
			Piece->SetupAttachment(Holder);
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Piece->SetCastShadow(true);
			Piece->RegisterComponent();
			Piece->SetRelativeLocation(Pivot);
			Piece->CreateMeshSection(0, NearPart.Vertices, NearPart.Triangles, NearPart.Normals, TArray<FVector2D>(), NearPart.Colors, TArray<FProcMeshTangent>(), false);
			Piece->SetMaterial(0, SteelInk);
			if (FarPart)
			{
				Piece->CreateMeshSection(1, FarPart->Vertices, FarPart->Triangles, FarPart->Normals, TArray<FVector2D>(), FarPart->Colors, TArray<FProcMeshTangent>(), false);
				Piece->SetMaterial(1, SteelInk);
				Piece->SetMeshSectionVisible(1, false);
			}
			ShipMeshes.Add(Piece);
			return Piece;
		};
		Ship.Guns.Reset();
		const TMap<FString, FVector>& Sockets = StageParts::SocketsOf(Ship.File);
		for (int32 G = 0; G + 1 < GunParts.Num() && G + 1 < GunNear.Num(); G += 2)
		{
			const StageParts::FModelPart& OfMount = Parted->List[GunParts[G]];
			const StageParts::FModelPart& OfBarrel = Parted->List[GunParts[G + 1]];
			const bool bFarGun = GunFar.Num() == GunNear.Num();
			FShip::FGun& Gun = Ship.Guns.AddDefaulted_GetRef();
			Gun.Part = OfMount.Name;
			Gun.Mount = GunMesh(Hull, GunPivots[G], GunNear[G], bFarGun ? &GunFar[G] : nullptr);
			Gun.BarrelAt = GunPivots[G + 1] - GunPivots[G];
			Gun.Barrel = GunMesh(Gun.Mount.Get(), Gun.BarrelAt, GunNear[G + 1], bFarGun ? &GunFar[G + 1] : nullptr);
			Gun.bFar = bFarGun;
			Gun.TurnAxis = OfMount.Axis;
			Gun.Least = OfMount.Least;
			Gun.Most = OfMount.Most;
			Gun.LiftAxis = OfBarrel.Axis;
			Gun.LiftLeast = OfBarrel.Least;
			Gun.LiftMost = OfBarrel.Most;
			Gun.Slide = OfBarrel.Slide;
			Gun.SlideMost = OfBarrel.SlideMost;
			// (her bow is the model's -X and her starboard its -Y: the muzzle's bearing from the barrel's pivot, 0 ahead,
			// 180 astern, is where the mount lies stowed)
			Gun.Rest = Gun.Part == TEXT("turret.Y") ? 180.0 : 0.0;
			if (const FVector* Muzzle = Sockets.Find(TEXT("muzzle.") + Gun.Part + TEXT(".1")))
			{
				const FVector Out = *Muzzle - OfBarrel.Pivot;
				Gun.Rest = FMath::RadiansToDegrees(FMath::Atan2(-Out.Y, -Out.X));
				Gun.Muzzle = *Muzzle * Ship.Stretch * UnitsPerMetre - GunPivots[G + 1];
				Gun.Bore = Gun.Muzzle.GetSafeNormal();
				Gun.bMuzzle = !Gun.Bore.IsNearlyZero();
			}
			Gun.Mount->SetVisibility(!Ship.bHidden);
			Gun.Barrel->SetVisibility(!Ship.bHidden);
		}
	}
	Ship.Hull->SetRelativeLocationAndRotation(Ship.Base, FRotator(0.0, Ship.Yaw, 0.0));
	if (Ship.FineName.IsEmpty())
	{
		// (an older hull's decks are measured now, while the scene is laid: asked for first as she was lost, they held up that
		// frame for 15 to 34 ms on the Mac)
		DecksOf(Ship);
	}
}

void AAirStage::Hit(int32 Id, const FString& Strike, double Now, const FString& ColumnRow, double Side)
{
	FShip* Ship = Ships.Find(Id);
	if (!Ship || Ship->bGone)
	{
		return;
	}
	Ship->Hits++;
	WakeStruck(Id, Strike);
	if (Ship->FirstHitAt < 0.0)
	{
		Ship->FirstHitAt = Now;
	}
	if (!Effects)
	{
		return;
	}
	// (the column of water beside her: this hit's own row, else the scene's for the strike, SetColumnRows; none, as before)
	const FString* Named = ColumnRows.Find(Strike);
	const FString Column = !ColumnRow.IsEmpty() ? ColumnRow : Named ? *Named : FString();
	if (Looks.IsReady())
	{
		// Each hit its own look (Battle/Fates): a fire put out or spreading, a torpedo's flooding and list, steam, a
		// bomb bursting on armour, a carrier's deck park going up. Hurt: each hit she has taken counts a quarter.
		Looks.Hit(Id, Ship->Given.Class, Strike, Ship->bHarbour, (Ship->Hits - 1) * 0.25, Now, Column, Side);
		// (and she rocks with it, where her look has it strike: SetRocking)
		double Along = 0.0;
		Looks.StruckAt(Id, Along);
		Jolt(*Ship, ShipRock::BlowOf(TCHAR_TO_UTF8(*Strike)),
			Side != 0.0 ? Side : Looks.SideOf(Id), Along, Now);
		if (Ship->bCrew)
		{
			CrewStruck(*Ship, Strike, Side, Now);
		}
		return;
	}
	const double U = UnitsPerMetre;
	const FRotator Turned(0.0, Ship->Yaw, 0.0);
	const FVector Along = Turned.RotateVector(FVector::ForwardVector), Abeam = Turned.RotateVector(FVector::RightVector);
	FVector Local = Ship->Base + Along * (Shown.FRandRange(-0.35f, 0.35f) * Ship->Long * U);
	if (Strike == TEXT("torpedo"))
	{
		// A torpedo: the column of water at her side, the side the run came from (the effects kit's torpedo, 22:59Z: the
		// tallest, narrowest column, over her mast, dark for its lower third).
		// (the side she was struck on where the scene gives it, Abeam her model's +Y, the side Side's +1 names; the stream's
		// draw is taken all the same, so every draw after it is as before. Inboard: the way to her from the column, so a row
		// that leans, the fleet action's sea_torpedo, falls back over her deck)
		const double Rolled = Shown.FRand() < 0.5f ? 1.0 : -1.0;
		const double Sign = Side != 0.0 ? (Side < 0.0 ? -1.0 : 1.0) : Rolled;
		Local += Abeam * ((Ship->Beam * 0.5 + 3.0) * U * Sign);
		Effects->ShellOfSize(GetActorTransform().TransformPosition(Local), Column.IsEmpty() ? FString(TEXT("torpedo")) : Column, TEXT("water"), false,
			GetActorTransform().TransformVectorNoScale(-Abeam * Sign));
		return;
	}
	// A bomb on her deck: the dive bombers' 250 kg, the level bombers' heavier armour-piercing bombs.
	FShipLie Lie;
	LieOf(*Ship, Lie);
	const double Share = FVector::DotProduct(Local - Ship->Base, Along) / FMath::Max(Ship->Long * U, 0.001);
	const FVector Struck = FShipLooks::InWorld(Lie, FShipLooks::FireSeat(Lie, Share, Ship->Beam * 0.5));
	Effects->ShellOfSize(Struck, Strike == TEXT("dive") ? TEXT("bomb250") : TEXT("bomb500"), TEXT("town"), true);
	if (Shown.FRand() < (Strike == TEXT("dive") ? 0.5f : 0.3f))
	{
		// (here and at every fire on a ship: a ship's fire, never a burning tank's, however small or low it is, the effects
		// kit's Burn bOnShip, 08a18f21; and one that rides with her)
		Looks.Light(Id, Lie, Share, Ship->Beam * 0.5, 240.0, Now, Effects, false);
	}
}

void AAirStage::SetColumnRows(const TMap<FString, FString>& Rows)
{
	ColumnRows.Reset();
	for (const TPair<FString, FString>& Row : Rows)
	{
		if (!Row.Value.IsEmpty())
		{
			ColumnRows.Add(Row.Key, Row.Value);
		}
	}
}

double AAirStage::SideOf(int32 Id, const FVector& WorldWay) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || Ship->bGone)
	{
		return 0.0;
	}
	// (the way in the stage's own frame, where her yaw is laid: Steer, and the hull's place under the actor)
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(WorldWay);
	return ShipTrueSide::OfWay(Ship->Yaw, Local.X, Local.Y);
}

void AAirStage::Out(int32 Id, const FString& Strike, double Now)
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || Ship->bGone || !Ship->How.IsEmpty() || !Effects || !Looks.IsReady())
	{
		return;
	}
	// (toward the side her looks have her on already, under -TheaterSeaTrueSide=1 or not: the out look's picker is its own and
	// has not her side, which the hits' picker keeps; none yet, the side it draws)
	Looks.Out(Id, Ship->Given.Class, Strike, Ship->bHarbour, Ship->Hits * 0.25, Now, Looks.SideOf(Id));
}

void AAirStage::Blast(FShip& Ship, bool bBig, double Now)
{
	if (!Effects)
	{
		return;
	}
	// The magazine forward: one blast on another, the biggest of the battle bigger again (ruling 238(5)).
	const double U = UnitsPerMetre;
	const FRotator Turned(0.0, Ship.Yaw, 0.0);
	const FVector Along = Turned.RotateVector(FVector::ForwardVector), Abeam = Turned.RotateVector(FVector::RightVector);
	// (her bow is toward the model's -X; her look may name the after magazine)
	const FVector Forward = Ship.Base - Along * (Ship.Long * (Ship.End == TEXT("aft") ? -0.25 : 0.25) * U);
	// (SEA-STRUCK.md, "A magazine": where the kit's recipe has one it is drawn whole, by her length, the biggest of the battle
	// bigger again, and none of these. At sea it tears her in two there: ShipTorn)
	const bool bWholeBlast = Effects->HasMagazine();
	const int32 Blasts = bWholeBlast ? 0 : bBig ? 7 : 3;
	Jolt(Ship, ShipRock::Blow::Magazine, Ship.Side, Ship.End == TEXT("aft") ? 0.25 : -0.25, Now, bBig ? 1.25 : 1.0);
	for (int32 K = 0; K < Blasts; ++K)
	{
		const FVector Spot = Forward + FVector(Shown.FRandRange(-1.0f, 1.0f) * Ship.Beam * 0.4 * U, Shown.FRandRange(-1.0f, 1.0f) * Ship.Beam * 0.4 * U, (Ship.High * 0.2 + K * 3.0) * U);
		Effects->ShellOfSize(GetActorTransform().TransformPosition(Spot), TEXT("bomb500"), TEXT("water"), true);
	}
	// (and the sea thrown up beside the magazine: off armour, the effects kit draws a column of white water; the scene's
	// row for it where it named one, SetColumnRows: the fleet action's heaviest)
	const FString* Magazine = ColumnRows.Find(TEXT("magazine"));
	Effects->ShellOfSize(GetActorTransform().TransformPosition(Forward + Abeam * ((Ship.Beam * 0.5 + 2.0) * (Shown.FRand() < 0.5f ? 1.0 : -1.0) * U)), Magazine ? *Magazine : FString(TEXT("bomb500")), TEXT("water"), false);
	// (in harbour she settles on the mud and burns on; at sea she is under in about 30 s, and her fire goes with her,
	// her oil's column on the water burning on where she went down: the ship looks thread, 15:25Z)
	FShipLie Lie;
	LieOf(Ship, Lie);
	if (bWholeBlast)
	{
		const FVector Bow = GetActorTransform().TransformVectorNoScale(-Along);
		Effects->Magazine(GetActorTransform().TransformPosition(Forward + FVector(0.0, 0.0, Ship.High * 0.2 * U)), GetActorTransform().TransformPosition(Ship.Base), Bow,
			static_cast<float>(Ship.Long), static_cast<float>(Ship.Beam), Ship.Goes, bBig ? 1.15f : 0.95f);
		if (ScarredSteel() && !Ship.FineName.IsEmpty())
		{
			// (and both sides of the wound are burnt black at once, and what lies next to it amidships by the time the cloud has
			// lifted off her: in the ink's own frame, her bow plus)
			const double Hers = Ship.End == TEXT("aft") ? -Ship.Long : Ship.Long;
			const float DeckUp = static_cast<float>(Ship.High * 0.2);
			Ship.Scars.Take(static_cast<float>(0.25 * Hers), 0.0f, DeckUp, 0, ShipScarCore::BurntOf(0.5 * Ship.Beam + 7.0), Now, 0.5);
			Ship.Scars.Take(static_cast<float>(0.12 * Hers), 0.0f, DeckUp, 0, ShipScarCore::BurntOf(0.5 * Ship.Beam + 3.0), Now, 4.0);
		}
	}
	Looks.Light(Ship.Given.Id, Lie, Ship.End == TEXT("aft") ? 0.25 : -0.25, Ship.Beam * (bBig ? 2.0 : 1.2), Ship.bHarbour ? 1800.0 : 32.0, Now, Effects, false);
	FShipLooks::Bits(Lie, Effects, GetActorTransform().TransformPosition(Forward + FVector(0.0, 0.0, Ship.High * 0.3 * U)), TEXT("magazine"), FVector::ZeroVector);
}

void AAirStage::PartHull(FShip& Ship)
{
	// (her model, whole as she was drawn, cut at Ship.Cut of her length from amidships: her hull keeps what is abaft it, Fore
	// takes what is forward of it)
	FMiniatureMesh Model;
	FString File;
	FVector Stretch;
	// (a finer ship from her middle form, painted as she was, and what drew her whole goes)
	TArray<FVector2D> Marks; // (what her worn steel asks of each point: none unless it is on)
	const bool bFine = Ship.FineHull && FineShips.IsValid() && FineShips->Model(Ship.FineName, ShipFineCore::Form::Mid, Model, Marks);
	if (!bFine)
	{
		StageParts::HullModel(Ship.Given, false, UnitsPerMetre, Model, File, Stretch, ShipPaint);
	}
	if (!bFine && File.IsEmpty())
	{
		StageParts::InStagePaint(Model, Ship.Given.Nation); // (as she was drawn whole: the stage's Measure 1 on the kit's miniature)
	}
	ShipIce::Glaze(Model, UnitsPerMetre, Frost, Ship.Given.Face, Clock); // S6 hook (ship ice): her halves keep the ice she had whole
	TArray<int32> Stern, Bow;
	for (int32 K = 0; K + 2 < Model.Triangles.Num(); K += 3)
	{
		const double X = (Model.Vertices[Model.Triangles[K]].X + Model.Vertices[Model.Triangles[K + 1]].X + Model.Vertices[Model.Triangles[K + 2]].X) / 3.0;
		(X < Ship.Cut * Ship.Long * UnitsPerMetre ? Bow : Stern).Append({ Model.Triangles[K], Model.Triangles[K + 1], Model.Triangles[K + 2] });
	}
	if (Bow.Num() > 0 && Stern.Num() > 0 && Ship.Hull)
	{
		Ship.Hull->CreateMeshSection(0, Model.Vertices, Stern, Model.Normals, Marks, Model.Colors, TArray<FProcMeshTangent>(), false);
		// (her halves are cut from her whole model, her guns in it as they lie stowed: those drawn on their own go)
		for (FShip::FGun& Gun : Ship.Guns)
		{
			if (Gun.Mount)
			{
				Gun.Mount->SetVisibility(false);
			}
			if (Gun.Barrel)
			{
				Gun.Barrel->SetVisibility(false);
			}
		}
		Ship.Guns.Reset();
		if (Ship.FineHull)
		{
			FoldGuns(Ship);
			Ship.GunsTurn.Reset();
			Ship.FineHull->SetVisibility(false);
			Ship.FineHull = nullptr;
		}
		if (Ship.bTwoMeshes)
		{
			// (her halves are cut from her near model: the far one goes, and the halves are drawn however far off she is)
			Ship.Hull->ClearMeshSection(1);
			Ship.Hull->SetMeshSectionVisible(0, true);
			Ship.bTwoMeshes = false;
		}
		UProceduralMeshComponent* Fore = NewObject<UProceduralMeshComponent>(this);
		Fore->SetupAttachment(Root);
		Fore->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Fore->SetCastShadow(true);
		Fore->RegisterComponent();
		Fore->CreateMeshSection(0, Model.Vertices, Bow, Model.Normals, Marks, Model.Colors, TArray<FProcMeshTangent>(), false);
		Fore->SetMaterial(0, Ship.Hull->GetMaterial(0)); // (the ink she was drawn whole with)
		Fore->SetVisibility(!Ship.bHidden);
		Fore->SetRelativeLocationAndRotation(Ship.Base, FRotator(0.0, Ship.Yaw, 0.0));
		Ship.Fore = Fore;
		ShipMeshes.Add(Fore);
	}
}

void AAirStage::Sink(int32 Id, const FString& How, bool bBig, double Now, const FString& End)
{
	FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->How.IsEmpty())
	{
		return;
	}
	FShipLie Lie;
	LieOf(*Ship, Lie); // (before her end moves or parts her: her decks are read off her while she is whole)
	Ship->How = How;
	Ship->SunkAt = Now;
	if (Wakes.IsValid())
	{
		Wakes->Fleet.Lost(Id, TCHAR_TO_UTF8(*How)); // (and all of her way)
	}
	if (const Fates::Fate* Look = Looks.Sink(Id, Ship->Given.Class, How, Ship->bHarbour, Now))
	{
		// Her end's details from her look; she goes on toward the side she was flooding on, where she was.
		Ship->Side = Looks.SideOf(Id) != 0.0 ? Looks.SideOf(Id) : (Look->Dial("side", 1.0) < 0.0 ? -1.0 : 1.0);
		Ship->Pace = FMath::Clamp(Look->Dial("pace", 1.0), 0.5, 2.0);
		Ship->Roll = Look->Dial("roll", -1.0);
		Ship->Cut = FMath::Clamp(Look->Dial("cut", 0.0), -0.35, 0.35);
		Ship->End = UTF8_TO_TCHAR(Look->DialText("end").c_str());
	}
	if (!End.IsEmpty())
	{
		// (the scene's word over the look's: a boat her crew scuttled floods aft first through her opened vents and goes by
		// the stern)
		Ship->End = End;
	}
	const double U = UnitsPerMetre;
	const FRotator Turned(0.0, Ship->Yaw, 0.0);
	const FVector Along = Turned.RotateVector(FVector::ForwardVector);
	if (How == TEXT("explode"))
	{
		Blast(*Ship, bBig, Now);
		if (Effects && Effects->HasMagazine() && !Ship->bHarbour && !Ship->bDocked)
		{
			Ship->Cut = Ship->End == TEXT("aft") ? ShipTorn::Place : -ShipTorn::Place;
			PartHull(*Ship);
			Ship->bTorn = Ship->Fore != nullptr;
		}
	}
	else if (How == TEXT("burn") && Effects)
	{
		// Ablaze from end to end: fires along her length that burn for the rest of the battle and after. Five small
		// fires, not three the width of her deck (the art director on build 1750's Akagi: three fires each 1.1 of her
		// beam sent up puffs 70 to 140 m across, a soft brown blur over her that hid the black column her burning oil
		// sends up; at under half her beam their flames still run her length and the column above her is Pearl
		// Harbor's, black at its foot, lumpy and leaning downwind).
		// (fires her hits have already lit count toward the five, FShipLooks::MostFires, but her end lights two at least:
		// her bow and her stern, so that she burns from end to end however her hits went)
		// (with the filmed fire on, the row "flyGroundFire", no two of them alike and most of them bigger: its smoke is black
		// from the flames up, so it joins the column and hides nothing; five drawn alike read as a row of candles, the Mac's
		// Midway of 24 December 2026)
		// (and where the scene burns her whole, SetWholeFires, none of these: BurnOil's one fire has all her length)
		const bool bFilmed = Effects->IsFilmed();
		bool bWhole = bWholeFires && bFilmed;
		if (bWhole)
		{
			// (at once, under way or not: she takes it with her, RideWhole. With no room for one more such fire, the five)
			Ship->Booms = 0;
			BurnOil(*Ship, Now);
			bWhole = OilLit.Contains(Id);
		}
		int32 Room = bWhole ? 0 : FMath::Max(2, FShipLooks::MostFires - Looks.FiresOn(Id, Now));
		Ship->Booms = bWhole ? 0 : -1;
		for (const FVector2D& Fire : { FVector2D(-0.4, 0.7), FVector2D(0.4, 0.9), FVector2D(0.0, 0.45), FVector2D(-0.2, 1.0), FVector2D(0.2, 0.6) })
		{
			if (Room-- <= 0)
			{
				break;
			}
			Looks.Light(Id, Lie, Fire.X, Ship->Beam * (bFilmed ? Fire.Y : 0.45), 1800.0, Now, Effects, true);
		}
	}
	else if (How == TEXT("break"))
	{
		// Broken in two amidships: her model cut in halves, bow and stern, each going its own way.
		PartHull(*Ship);
		if (Effects)
		{
			Effects->ShellOfSize(GetActorTransform().TransformPosition(Ship->Base + FVector(0.0, 0.0, 3.0 * U)), TEXT("bomb500"), TEXT("water"), true);
			if (Ship->bUnderWay)
			{
				// (under way she takes her fires with her, one on each side of the break, until the sea comes over them)
				for (const double Off : { -0.05, 0.09 })
				{
					Looks.Light(Id, Lie, Ship->Cut + Off, Ship->Beam * 0.8, 400.0, Now, Effects, false);
				}
			}
			else
			{
				Effects->Burn(GetActorTransform().TransformPosition(Ship->Base), static_cast<float>(Ship->Beam), 400.0f, -1, true);
			}
		}
	}
	else if (Effects)
	{
		// Settling, going down, rolling over: the water boiling white round her (the effects kit's churn: a low boil,
		// no flash; MoveShip keeps it going along her waterline), and a little smoke.
		Effects->ShellOfSize(GetActorTransform().TransformPosition(Ship->Base + Along * (Shown.FRandRange(-0.3f, 0.3f) * Ship->Long * U)), TEXT("churn"), TEXT("water"));
		if (Shown.FRand() < 0.5f)
		{
			Looks.Light(Id, Lie, 0.0, Ship->Beam * 0.6, 600.0, Now, Effects, false);
		}
	}
	// (her oil: at once where she lies still; a ship under way runs on out of it, so it waits for her, LightOil, unless it is
	// the fire along all of her, which goes with her)
	Ship->bOilOwed = Ship->bUnderWay && !OilLit.Contains(Id);
	if (!Ship->bUnderWay)
	{
		BurnOil(*Ship, Now);
	}
	MoveShip(*Ship, Now);
	if (Ship->bCrew)
	{
		CrewSinks(*Ship, Now);
	}
}

void AAirStage::LightOil(int32 Id, double Now)
{
	FShip* Ship = Ships.Find(Id);
	if (Ship && Ship->bOilOwed)
	{
		BurnOil(*Ship, Now);
	}
}

void AAirStage::BurnOil(FShip& Ship, double Now)
{
	Ship.bOilOwed = false;
	// Her oil burning on the water where she lies: a fat black column off the slick, one fire a ship, its reach 0.6 of
	// her length, until the scene ends. A ship ablaze from end to end takes the same black column, its slick round her
	// and the fires on her deck at its foot (the art director on build 1734: Akagi's greyer deck column read pale
	// grey-brown, some 97 luma, where a carrier burning end to end sends up Pearl Harbor's black).
	// A submarine going down leaves none. At most MostOilFires columns (the effects kit, 05:25Z: at 24 the shell bursts
	// get no room at all): past that a battleship's or a carrier's puts out a destroyer's, and a destroyer's is not lit.
	const int32 Id = Ship.Given.Id;
	if (Ship.Given.Class != TEXT("ss") && !OilLit.Contains(Id))
	{
		const int32 Rank = StageParts::OilRank(Ship.Given.Class);
		bool bLight = OilLit.Num() < MostOilFires;
		if (!bLight)
		{
			int32 Least = -1;
			for (const TPair<int32, int32>& Lit : OilLit)
			{
				const FShip* Other = Ships.Find(Lit.Key);
				if (Other && Other->Booms >= 0)
				{
					continue; // (ablaze from end to end: put out, she would stand there with nothing on her at all)
				}
				if (Lit.Value < Rank && (Least < 0 || Lit.Value < OilLit.FindRef(Least)))
				{
					Least = Lit.Key;
				}
			}
			if (Least >= 0)
			{
				StageParts::OilStop(Effects, 238000 + Least);
				OilLit.Remove(Least);
				bLight = true;
			}
		}
		if (bLight)
		{
			// A ship lost to fire stands under her own column, leaning downwind and paling as it climbs (the effects kit's
			// "ablaze" row, 01f2dfc7; the art director on Midway 06: a soft black ball, not a column), grown as a fire
			// burning since her first hit and three minutes at least (Akagi burned for hours). One that goes down leaves
			// her burning oil, as before. A kit without the ablaze row draws "sunk".
			const bool bAblaze = Ship.How == TEXT("burn");
			if (bAblaze && Ship.Booms >= 0)
			{
				BurnWhole(Ship, Now);
				OilLit.Add(Id, Rank);
				return;
			}
			// (one that ran on to where she lies grows hers from there: a grown one would hang where she has never been)
			const float Since = bAblaze && !Ship.bUnderWay ? static_cast<float>(FMath::Max(180.0, Ship.FirstHitAt >= 0.0 ? Now - Ship.FirstHitAt : 0.0)) : 0.0f;
			Ship.bOilBeside = bLastBreath && !bAblaze && !Ship.bHarbour && !Ship.bDocked;
			if (Ship.bOilBeside)
			{
				// (over her it would be a wall of flames between her and the camera that stays with her until she is under. Her
				// model's bow is its -X, so her yaw is her heading and half a turn)
				const double Heading = FMath::DegreesToRadians(Ship.Yaw + 180.0);
				const double Downwind = FMath::DegreesToRadians(HeadingToYaw(FMath::DegreesToRadians(SeaDownwind) - StageTurn));
				const double Side = ShipEnd::OilSide(Heading, Downwind + UE_DOUBLE_PI), Reach = 0.6 * Ship.Long;
				// (the row "sunk": an oval as long as its reach and 0.4 of that across)
				const FVector Off = FVector(-FMath::Sin(Heading), FMath::Cos(Heading), 0.0) * (Side * ShipEnd::OilOff(Ship.Beam, Ship.Long, 0.2 * Reach) * UnitsPerMetre);
				Ship.OilAt = GetActorTransform().TransformPosition(Ship.Base + Off);
				const FVector Lies = GetActorTransform().TransformVectorNoScale(FVector(FMath::Cos(Heading), FMath::Sin(Heading), 0.0)) * (0.5 * Reach);
				Effects->ShipFire(238000 + Id, Ship.OilAt, static_cast<float>(Reach), TEXT("sunk"), Lies, 0.0f, 0.0, Since);
				OilLit.Add(Id, Rank);
				return;
			}
			if (StageParts::OilFire(Effects, 238000 + Id, GetActorTransform().TransformPosition(Ship.Base), static_cast<float>(Ship.Long * 0.6), bAblaze ? TEXT("ablaze") : TEXT("sunk"), Since))
			{
				OilLit.Add(Id, Rank);
			}
		}
	}
}

bool AAirStage::OilBeside(int32 Id, FVector& Out) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->bOilBeside || !OilLit.Contains(Id))
	{
		return false;
	}
	Out = Ship->OilAt;
	return true;
}

double AAirStage::WholeShift(int32 Id)
{
	const double Turn = Id * 0.6180339887;
	return 0.26 * (Turn - FMath::FloorToDouble(Turn));
}

void AAirStage::BurnWhole(FShip& Ship, double Now)
{
	// (the owner, 24 December 2026, of a burning carrier: "looks really bad", "Make it look great". One fire has her from end
	// to end, the effects kit's row "wall": no two ships' alike, and each a little nearer her bow or her stern than the next)
	FShipLie Lie;
	LieOf(Ship, Lie);
	const double Half = 0.5 * Ship.Long, Shift = WholeShift(Ship.Given.Id);
	// Her deck where it burns: the middle one of three places along her, so that no island, turret or funnel top is taken for it.
	double Tops[3];
	for (int32 K = 0; K < 3; ++K)
	{
		Tops[K] = FShipLooks::FireSeat(Lie, 0.3 * (K - 1), 0.4 * Ship.Beam).Z;
	}
	const double DeckZ = FMath::Max(FMath::Min(Tops[0], Tops[1]), FMath::Min(FMath::Max(Tops[0], Tops[1]), Tops[2]));
	// (grown as a fire that began with the hits that lit it, a few seconds and no more: it takes hold as the eye watches)
	float Since = Ship.FirstHitAt >= 0.0 && !Ship.bUnderWay ? static_cast<float>(FMath::Clamp(Now - Ship.FirstHitAt, 0.0, 6.0)) : 0.0f;
	// (item 161; the Mac's Midway of 24 December: from one still to the next, a second, all her after half stood in flame at its
	// full height and ended in a straight edge. A fire breaks out where she was struck, her looks' last burst on her or beside
	// her, else a place of her own, and runs along her deck from there)
	static const bool bAtOnce = FParse::Param(FCommandLine::Get(), TEXT("TheaterShipFireAtOnce"));
	if (!bAtOnce)
	{
		const double Turn = Ship.Given.Id * 0.7548776662;
		double Share = 0.3 - 0.6 * (Turn - FMath::FloorToDouble(Turn)); // (of her length, minus toward her bow, as StruckAt's)
		Looks.StruckAt(Ship.Given.Id, Share);
		Ship.BurnsFrom = FMath::Clamp(-2.0 * Share - Shift, -0.85, 0.45); // (inside the part of her that burns)
		Ship.BurnsSince = Now;
		Since = 0.0f;
	}
	Effects->ShipFire(238000 + Ship.Given.Id, FShipLooks::InWorld(Lie, FVector(-Shift * Half, 0.0, DeckZ)), static_cast<float>(Ship.Long * 0.6), TEXT("wall"),
		FShipLooks::WayInWorld(Lie, FVector(-1.0, 0.0, 0.0)) * Half, static_cast<float>(0.42 * Ship.Beam), 0.0, Since, bAtOnce ? 9.0f : static_cast<float>(Ship.BurnsFrom));
	Ship.BurnsDeck = DeckZ;
	Ship.bBurnsGoing = Ship.bUnderWay;
	OpenWhole(Ship, Lie, bAtOnce);
	RideWhole(Ship);
	if (ScarredSteel() && !Ship.FineName.IsEmpty())
	{
		// What it leaves on her: burnt out along all of it, black from side to side, marks so close that they run together. (Fewer
		// and lighter ones made a pale flight deck spotted, like a coat of camouflage. In the ink's own frame, her bow plus. The
		// row's "line" is -0.92 to 0.5.)
		constexpr double From = -0.92, To = 0.5;
		const int32 Marks = FMath::Clamp(FMath::RoundToInt32((To - From) * Half / FMath::Max(0.65 * Ship.Beam, 4.0)), 3, 9);
		const ShipScarCore::Size Soot = ShipScarCore::BurntOf(FMath::Clamp(0.95 * Ship.Beam, 6.0, 30.0));
		for (int32 K = 0; K < Marks; ++K)
		{
			const double Lies = From + (To - From) * (K + 0.5) / Marks;
			// (each from when the fire comes to it, so that nothing is burnt before it has: item 161)
			const double Later = bAtOnce ? 0.0 : ShipFireRun::Reaches(ShipFireRun::OnDeck(Lies), ShipFireRun::OnDeck(Ship.BurnsFrom), ShipFireRun::Seconds);
			Ship.Scars.Take(static_cast<float>((Lies + Shift) * Half), static_cast<float>((K % 2 ? 0.15 : -0.15) * Ship.Beam), static_cast<float>(DeckZ), 0, Soot, Now + Later, ShipScarCore::FireSpreads);
		}
	}
}

void AAirStage::OpenWhole(FShip& Ship, const FShipLie& Lie, bool bAtOnce)
{
	// (AIR-SCENE.md item 177; the owner, 25 December 2026, of a struck carrier: "Shouldn't smoke be coming out of the windows? It's
	// not just coming out a random side of the ship". The fire's flames on her sides stood at places of the kit's own choosing)
	for (const FShip::FMouth& Was : Ship.BurnsOut)
	{
		Effects->HullSmokeOut(Was.Id);
	}
	Ship.BurnsOut.Reset();
	if (Ship.FineName.IsEmpty() || !Effects->HasHullSmoke())
	{
		return;
	}
	const std::vector<ShipOpenings::Opening> Lit = ShipFireMouths::Of(FShipLooks::Openings(), std::string(TCHAR_TO_UTF8(*Ship.FineName)), 0.5 * Ship.Long, WholeShift(Ship.Given.Id),
		Ship.BurnsFrom, bAtOnce, static_cast<uint32>(Ship.Given.Id));
	if (Lit.empty())
	{
		return;
	}
	Effects->ShipFireShut(238000 + Ship.Given.Id);
	int32 Next = 340000 + (Ship.Given.Id % 1000) * 32;
	for (const ShipOpenings::Opening& One : Lit)
	{
		FShip::FMouth& Mouth = Ship.BurnsOut.AddDefaulted_GetRef();
		Mouth.Id = Next++;
		Mouth.Mine = FVector(One.X, One.Y, One.Z);
		Mouth.Way = FVector(One.WayX, One.WayY, One.WayZ);
		FBattleEffects::FHullMouth Is;
		Is.At = FShipLooks::InWorld(Lie, Mouth.Mine);
		Is.Way = FShipLooks::WayInWorld(Lie, Mouth.Way);
		Is.Wide = static_cast<float>(One.Wide);
		Is.High = static_cast<float>(One.High);
		Is.Share = static_cast<float>(One.Share);
		Is.After = static_cast<float>(One.After);
		Is.Seconds = 1800.0f; // (as long as the battle lasts: she burned for hours)
		Is.Over = static_cast<float>(One.Over);
		Is.Out = static_cast<float>(One.Out);
		Effects->HullSmoke(Mouth.Id, Is);
	}
}

void AAirStage::RideWhole(FShip& Ship)
{
	// A ship lost to fire runs on for a minute or two before her way is off her, and her fire goes with her: its place each frame
	// as BurnWhole laid it, and how she goes, by which its flames lean and its smoke is left astern.
	if (!Effects || (!Ship.bBurnsGoing && Ship.BurnsOut.IsEmpty()))
	{
		return;
	}
	FShipLie Lie;
	LieOf(Ship, Lie);
	for (const FShip::FMouth& Mouth : Ship.BurnsOut)
	{
		const FVector At = FShipLooks::InWorld(Lie, Mouth.Mine);
		if (Lie.World.InverseTransformPosition(At).Z > Lie.SeaZ) // (none smokes under water)
		{
			Effects->HullSmokeMove(Mouth.Id, At, FShipLooks::WayInWorld(Lie, Mouth.Way), Lie.Goes);
		}
	}
	if (!Ship.bBurnsGoing)
	{
		return;
	}
	const double Half = 0.5 * Ship.Long;
	Effects->ShipFireMove(238000 + Ship.Given.Id, FShipLooks::InWorld(Lie, FVector(-WholeShift(Ship.Given.Id) * Half, 0.0, Ship.BurnsDeck)),
		FShipLooks::WayInWorld(Lie, FVector(-1.0, 0.0, 0.0)) * Half, Ship.Goes);
}

void AAirStage::Explosions(FShip& Ship, double Now)
{
	// Her fuelled aircraft, her bombs and her petrol going up along her as the fire reaches them (Akagi, Kaga and Soryu on 4 June
	// 1942: struck with their strikes fuelled and armed, each blew up again and again for the first minutes): quick at first,
	// then now and then. A ship with no aircraft has only the first few, her ready ammunition.
	static const double At[] = { 0.05, 0.6, 1.5, 2.7, 4.4, 6.8, 10.5, 17.0, 29.0, 47.0, 75.0 };
	const FString& Class = Ship.Given.Class;
	const bool bCarrier = Class == TEXT("cv") || Class == TEXT("cvl") || Class == TEXT("cve");
	const int32 All = bCarrier ? static_cast<int32>(UE_ARRAY_COUNT(At)) : 4;
	while (Ship.Booms < All && Now >= Ship.SunkAt + At[Ship.Booms])
	{
		const int32 K = Ship.Booms++;
		if (!Effects || Now > Ship.SunkAt + At[K] + 1.5)
		{
			continue; // (a clock run on past it: not all of them at once)
		}
		FShipLie Lie;
		LieOf(Ship, Lie);
		// (where the fire is, on one side of her and then the other, never two together at one place)
		const double Turn = (K + Ship.Given.Id * 3) * 0.7548776662;
		double Share = -0.86 + 1.3 * (Turn - FMath::FloorToDouble(Turn)) + WholeShift(Ship.Given.Id);
		if (Ship.BurnsSince >= 0.0 && Ship.SunkAt + At[K] < Ship.BurnsSince + 2.0 * ShipFireRun::Seconds)
		{
			// (item 161: while the fire runs along her, what it reaches goes up at its edge, toward her bow and her stern by turns)
			Share = ShipFireRun::Edge(Ship.BurnsFrom, K, Ship.SunkAt + At[K] + 0.2 - Ship.BurnsSince) + WholeShift(Ship.Given.Id);
		}
		const FVector Seat = FShipLooks::FireSeat(Lie, -0.5 * FMath::Clamp(Share, -0.9, 0.9), 0.4 * Ship.Beam);
		Jolt(Ship, ShipRock::Blow::Boom, K % 2 ? 1.0 : -1.0, -0.5 * FMath::Clamp(Share, -0.9, 0.9), Now);
		const FVector Where = FShipLooks::InWorld(Lie, Seat);
		// Petrol: a ball of fire off the deck. A bomb or a warhead: a burst that throws her deck about.
		if (K % 3 != 1)
		{
			Effects->FuelBall(Where + FVector(0.0, 0.0, 0.1 * Ship.Beam * UnitsPerMetre), Shown.FRandRange(0.45f, 0.8f) * static_cast<float>(Ship.Beam), FVector(0.0, 0.0, Shown.FRandRange(5.0f, 11.0f) * UnitsPerMetre), Ship.Goes);
		}
		if (K % 3 != 0)
		{
			Effects->ShellOfSize(Where, K == 1 ? TEXT("bomb500") : TEXT("bomb250"), TEXT("town"), true, FVector::ZeroVector, Ship.Goes);
		}
		FShipLooks::Bits(Lie, Effects, Where, K == 1 ? TEXT("bomb250") : TEXT("boom"), FVector::ZeroVector);
	}
}

double AAirStage::EndSideOf(const FShip& Ship)
{
	// (each ship lists to a side of her own: the side she was flooding on, else her look's, else by her id)
	return Ship.Side != 0.0 ? Ship.Side : (Ship.Given.Id % 2) ? 1.0 : -1.0;
}

ShipEnd::Hers AAirStage::EndOf(const FShip& Ship)
{
	ShipEnd::Hers Is;
	Is.How = TCHAR_TO_UTF8(*Ship.How);
	Is.Side = EndSideOf(Ship);
	// (bow or stern first: her look's, else by the ship; on an even keel, all but level)
	Is.Down = Ship.End == TEXT("bow") ? 1.0 : Ship.End == TEXT("stern") ? -1.0 : Ship.End == TEXT("even") ? 0.15 * Is.Side : Is.Side;
	if (Ship.How == TEXT("explode"))
	{
		Is.Down = Ship.End == TEXT("aft") ? -1.0 : 1.0;
	}
	Is.Roll = Ship.Roll;
	Is.Beam = Ship.Beam;
	Is.High = Ship.High;
	Is.bHarbour = Ship.bHarbour;
	Is.bTorn = Ship.bTorn;
	Is.bFlat = Ship.Given.Class == TEXT("cv") || Ship.Given.Class == TEXT("cvl") || Ship.Given.Class == TEXT("cve");
	return Is;
}

bool AAirStage::GoesDown(int32 Id, double Now, ShipEnd::Hers& Out, double& OutT, double& OutPace) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || Ship->bGone || Ship->How.IsEmpty())
	{
		return false;
	}
	Out = EndOf(*Ship);
	OutPace = FMath::Max(Ship->Pace, 0.25);
	OutT = FMath::Max(0.0, Now - Ship->SunkAt) / OutPace;
	return true;
}

void AAirStage::Breathe(FShip& Ship, const FVector& At, double T)
{
	if (!Effects || Ship.bHarbour || Ship.bDocked)
	{
		return;
	}
	if (Ship.BreathesAt < 0.0)
	{
		const ShipEnd::Air Last = ShipEnd::LastAir(EndOf(Ship), Ship.Long);
		Ship.BreathesAt = Last.At;
		Ship.BreathesOver = Last.Where;
	}
	if (T < Ship.BreathesAt)
	{
		Ship.bBreathed = false; // (a clock run back)
		return;
	}
	if (Ship.bBreathed)
	{
		return;
	}
	Ship.bBreathed = true;
	if (T > Ship.BreathesAt + 3.0)
	{
		return; // (looked at late: it is over)
	}
	// (three to a cruiser's length, over the end that goes last; her model's bow is its -X)
	const FVector Along = FRotator(0.0, Ship.Yaw, 0.0).RotateVector(FVector::ForwardVector);
	const int32 Boils = FMath::Clamp(FMath::RoundToInt(Ship.Long / 55.0), 2, 5);
	for (int32 K = 0; K < Boils; ++K)
	{
		const double X = (((K + 0.5) / Boils - 0.5) * 0.4 - Ship.BreathesOver) * Ship.Long;
		Effects->ShellOfSize(GetActorTransform().TransformPosition(At + Along * (X * UnitsPerMetre)), TEXT("churn_last"), TEXT("water"));
	}
}

void AAirStage::MoveShip(FShip& Ship, double Now)
{
	if (Ship.bGone || !Ship.Hull)
	{
		return;
	}
	// (what she still moves from blows, on top of how she is steered: SetRocking's bUnderWayToo; none otherwise, a ship nobody
	// steers having it in her Way list, trim and heave already)
	const ShipRock::Lean Struck = bRockUnderWay && Ship.bUnderWay ? Ship.Lay : ShipRock::Lean();
	if (Ship.How.IsEmpty())
	{
		// Afloat: her looks' list, trim and settle (a torpedo's flooding, a bow stove in), eased in, counter-flooded back.
		double List = 0.0, Trim = 0.0, Settle = 0.0;
		// (a ship under way is laid every frame, where she has steamed to, her heel and pitch on her looks' pose)
		if (Looks.Pose(Ship.Given.Id, Now, List, Trim, Settle) || Ship.bUnderWay)
		{
			Settle = Ship.bDocked ? FMath::Min(Settle, 0.5) : Settle;
			Ship.Hull->SetRelativeLocationAndRotation(Ship.Base - FVector(0.0, 0.0, (Settle - Ship.WayHeave - Struck.Heave) * UnitsPerMetre), FRotator(Trim + Ship.WayTrim + Struck.Trim, Ship.Yaw, List + Ship.WayList + Struck.List));
		}
		return;
	}
	// (her end's pace: her look may make it quicker or slower than the stage's own)
	const double T = FMath::Max(0.0, Now - Ship.SunkAt) / FMath::Max(Ship.Pace, 0.25);
	const double Side = EndSideOf(Ship);
	// (and goes on from the list, trim and settle she had when her end came)
	double WasList = 0.0, WasTrim = 0.0, WasSettle = 0.0;
	Looks.Pose(Ship.Given.Id, Ship.SunkAt, WasList, WasTrim, WasSettle);
	// (how a ship goes down is Battle/ShipEnd.h's, which the film camera reads too)
	const ShipEnd::Pose Goes = ShipEnd::Lies(EndOf(Ship), T);
	double Depth = Goes.Depth, Pitch = Goes.Pitch, Roll = Goes.Roll;
	const double Break = Goes.Break;
	Roll += WasList + Ship.WayList + Struck.List;
	Pitch += WasTrim + Ship.WayTrim + Struck.Trim;
	Depth += WasSettle - Ship.WayHeave - Struck.Heave;
	if (Ship.bDocked)
	{
		// (on a dock's floor she goes no lower: Cassin and Downes burned out where they lay, Cassin rolled onto Downes)
		Depth = FMath::Min(Depth, 0.5);
	}
	const FVector At = Ship.Base - FVector(0.0, 0.0, Depth * UnitsPerMetre);
	if (Ship.Fore && Ship.bTorn)
	{
		// (torn in two by her magazine: each part turns about its torn end at the waterline, ShipTorn, and goes on from the
		// list and trim she had. A positive pitch lifts the model's +X, so the bow's part stands up with a negative one)
		const double CutX = Ship.Cut * Ship.Long, ForeLong = 0.5 * Ship.Long + CutX, RestLong = Ship.Long - ForeLong;
		const FVector Wound(CutX * UnitsPerMetre, 0.0, 0.0), AtRest = FRotator(0.0, Ship.Yaw, 0.0).RotateVector(Wound);
		const auto Lay = [&](UProceduralMeshComponent* Mesh, bool bFore)
		{
			const double Long = bFore ? ForeLong : RestLong;
			const ShipTorn::Part Part = ShipTorn::Lies(T, Long < 0.5 * Ship.Long, Long, Ship.High);
			const FRotator Turn(Pitch + (bFore ? -Part.Rise : Part.Rise), Ship.Yaw, Roll + Side * Part.Roll);
			Mesh->SetRelativeLocationAndRotation(At + AtRest - Turn.RotateVector(Wound) - FVector(0.0, 0.0, Part.Depth * UnitsPerMetre), Turn);
		};
		Lay(Ship.Hull, false);
		Lay(Ship.Fore, true);
	}
	else if (Ship.Fore)
	{
		// The stern's half lifts its stern (+X up is a nose-up pitch), the bow's half its bow: a V, sinking at the break.
		Ship.Hull->SetRelativeLocationAndRotation(At, FRotator(Break, Ship.Yaw, Roll));
		Ship.Fore->SetRelativeLocationAndRotation(At, FRotator(-Break, Ship.Yaw, Roll));
	}
	else
	{
		// (a positive pitch lifts the model's +X, her stern: the bow goes down)
		Ship.Hull->SetRelativeLocationAndRotation(At, FRotator(Pitch, Ship.Yaw, Roll));
	}
	// The sea boiling round her while she settles, goes down, rolls over or breaks: the effects kit's churn, one to every
	// 25 to 30 m of her waterline, every 4 to 6 s (the effects kit, 22:59Z), for her first minute or so, off both sides.
	// (not on a dock's floor, and not for a ship burning on the water; a clock run back starts it again)
	if (Effects && Ship.How != TEXT("burn") && !Ship.bDocked && T < (Ship.bHarbour ? 50.0 : 80.0) && Depth < Ship.High
		&& (Now >= Ship.NextChurn || Now < Ship.NextChurn - 10.0))
	{
		Ship.NextChurn = Now + Shown.FRandRange(4.0f, 6.0f);
		const FRotator Turned(0.0, Ship.Yaw, 0.0);
		const FVector Along = Turned.RotateVector(FVector::ForwardVector), Abeam = Turned.RotateVector(FVector::RightVector);
		const auto Boil = [&](double From, double To, int32 Churns)
		{
			for (int32 K = 0; K < Churns; ++K)
			{
				const double Share = (K + Shown.FRandRange(0.2f, 0.8f)) / Churns;
				const double Off = (Ship.Beam * 0.5 + Shown.FRandRange(0.5f, 3.0f)) * (K % 2 ? 1.0 : -1.0);
				Effects->ShellOfSize(GetActorTransform().TransformPosition(At + (Along * FMath::Lerp(From, To, Share) + Abeam * Off) * UnitsPerMetre), TEXT("churn"), TEXT("water"));
			}
		};
		if (Ship.Fore && Ship.bTorn)
		{
			// (each part of a ship torn in two only where the sea still breaks along it, closer together and twice as often)
			Ship.NextChurn = Now + Shown.FRandRange(2.0f, 3.2f);
			const double CutX = Ship.Cut * Ship.Long;
			for (const bool bFore : { true, false })
			{
				const double Long = bFore ? 0.5 * Ship.Long + CutX : 0.5 * Ship.Long - CutX;
				double From = 0.0, To = 0.0;
				ShipTorn::Awash(ShipTorn::Lies(T, Long < 0.5 * Ship.Long, Long, Ship.High), Long, 0.28 * Ship.Beam, 0.25 * Ship.Beam, From, To);
				if (From < Long - 0.5)
				{
					Boil(CutX + (bFore ? -From : From), CutX + (bFore ? -To : To), FMath::Clamp(FMath::RoundToInt((To - From) / 20.0), 1, 5));
				}
			}
		}
		else
		{
			Boil(-0.5 * Ship.Long, 0.5 * Ship.Long, FMath::Clamp(FMath::RoundToInt(Ship.Long / Shown.FRandRange(25.0f, 30.0f)), 1, 7));
		}
	}
	if (bLastBreath)
	{
		Breathe(Ship, At, T);
	}
	if (Depth >= Ship.High + 25.0)
	{
		Ship.bGone = true;
		Ship.Hull->SetVisibility(false);
		if (Ship.Fore)
		{
			Ship.Fore->SetVisibility(false);
		}
		for (FShip::FGun& Gun : Ship.Guns)
		{
			if (Gun.Mount)
			{
				Gun.Mount->SetVisibility(false);
			}
			if (Gun.Barrel)
			{
				Gun.Barrel->SetVisibility(false);
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Ships that rock when they are struck (AIR-SCENE.md item 171). The owner, 25 December 2026: "if a boat gets hit shouldnt
// it rock a bit or a lot?" The numbers and the reasons are Battle/ShipRock.h's; here are the ships.

ShipRock::Body AAirStage::BodyOf(const FShip& Ship)
{
	ShipRock::Body Body;
	Body.Long = Ship.Long;
	Body.Beam = Ship.Beam;
	Body.bAtSea = !Ship.bHarbour;
	Body.Id = Ship.Given.Id;
	return Body;
}

void AAirStage::Jolt(FShip& Ship, ShipRock::Blow What, double Side, double Along, double Now, double Share)
{
	if (!bRocking || (Ship.bUnderWay && !bRockUnderWay) || Ship.bDocked)
	{
		return;
	}
	ShipRock::Strike Hit;
	Hit.At = Now;
	Hit.What = What;
	Hit.Side = Side;
	Hit.Along = Along;
	Hit.Share = Share;
	Ship.Rocks.Take(Hit);
}

void AAirStage::NearMiss(const FVector& WorldAt, double Kilos, double Now)
{
	if (!bRocking || !bRaised)
	{
		return;
	}
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldAt);
	for (TPair<int32, FShip>& Pair : Ships)
	{
		FShip& Ship = Pair.Value;
		if (Ship.bGone || !Ship.Hull)
		{
			continue;
		}
		// (in her own frame, metres: along her, plus toward her stern, and across. How far off her side or her ends it fell)
		const FVector Mine = FRotator(0.0, Ship.Yaw, 0.0).UnrotateVector(Local - Ship.Base) / UnitsPerMetre;
		const double Off = FMath::Sqrt(FMath::Square(FMath::Max(0.0, FMath::Abs(Mine.X) - 0.5 * Ship.Long)) + FMath::Square(FMath::Max(0.0, FMath::Abs(Mine.Y) - 0.5 * Ship.Beam)));
		const double Reach = Kilos >= 500.0 ? 45.0 : 30.0;
		if (Off < Reach)
		{
			Jolt(Ship, ShipRock::Blow::Near, Mine.Y < 0.0 ? -1.0 : 1.0, FMath::Clamp(Mine.X / FMath::Max(Ship.Long, 1.0), -0.5, 0.5), Now,
				(Kilos >= 500.0 ? 1.0 : 0.7) * FMath::Square(1.0 - Off / Reach));
		}
	}
}

void AAirStage::RockShips(double Now)
{
	const UWorld* Here = GetWorld();
	const APlayerController* Player = Here ? Here->GetFirstPlayerController() : nullptr;
	const FVector Eye = Player && Player->PlayerCameraManager ? Player->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	if (HullWaves.IsValid())
	{
		StepHull(Now, Eye);
	}
	for (TPair<int32, FShip>& Pair : Ships)
	{
		FShip& Ship = Pair.Value;
		if (bRockUnderWay && Ship.bUnderWay)
		{
			// (one somebody steers is laid afresh every frame, her ride on the sea with it: the blows alone, on top, MoveShip)
			Ship.Lay = Ship.Rocks.Moving(Now) ? Ship.Rocks.Lies(BodyOf(Ship), Now, 0.0) : ShipRock::Lean();
			continue;
		}
		if (Ship.bUnderWay || Ship.bDocked || Ship.bGone || Ship.bHidden || !Ship.Hull)
		{
			continue;
		}
		// (less of the sea's ride as she fills, and little of it under a fire that has all her length: its flames stand where
		// they were lit, and her deck must not come away from under them)
		const double Ended = Ship.How.IsEmpty() ? 0.0 : StageParts::Ease(FMath::Max(0.0, Now - Ship.SunkAt) / 20.0);
		const double SeaShare = 1.0 - Ended * (Ship.How == TEXT("burn") ? 0.6 : 1.0);
		const ShipRock::Body Body = BodyOf(Ship);
		ShipRock::Lean Lies = Ship.Rocks.Lies(Body, Now, SeaShare);
		// (one whose move nobody could see is let lie: under a third of a point of the picture at her distance. A moved ship
		// has her shadow drawn afresh, and a fleet is mostly far off)
		const double Off = FVector::Dist(Eye, Ship.Hull->GetComponentLocation()) / UnitsPerMetre;
		if (HullWaves.IsValid() && Wakes.IsValid())
		{
			Lies = RideWaves(Ship, Now, Off, SeaShare, Wakes->Fleet.SpeedOf(Pair.Key), Wakes->Fleet.CameOf(Pair.Key), Lies); // (the row flyHullSea)
		}
		if (ShipRock::Apart(Body, Lies, Ship.Lay) < FMath::Max(0.004, 0.00025 * Off))
		{
			continue;
		}
		Ship.Lay = Lies;
		Ship.WayList = Lies.List;
		Ship.WayTrim = Lies.Trim;
		Ship.WayHeave = Lies.Heave;
		if (Ship.How.IsEmpty())
		{
			// (MoveShip, which comes after, lays her on her looks' list and trim where she has any; one that has none it would
			// leave where she is)
			Ship.Hull->SetRelativeLocationAndRotation(Ship.Base + FVector(0.0, 0.0, Lies.Heave * UnitsPerMetre), FRotator(Lies.Trim, Ship.Yaw, Lies.List));
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The water the ships make (AIR-SCENE.md item 196). The Mac's picture of 25 December had a carrier at Midway standing on the
// sea as if she were parked. How she loses her way when she is struck is Battle/AirWakes.h's; how the water looks, the sea
// battles' own (Battle/SeaFoam.h); here are the ships and the eye.

bool AAirStage::SetWakes(bool bOn)
{
	if (!bOn)
	{
		HullWaves.Reset();
		Wakes.Reset();
		if (WakeMesh)
		{
			WakeMesh->ClearMeshSection(0);
		}
		return false;
	}
	if (Wakes.IsValid())
	{
		return true;
	}
	UMaterialInterface* Torn = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_SeaFoam.M_SeaFoam"));
	if (!Torn)
	{
		UE_LOG(LogTheater, Warning, TEXT("Stage: M_SeaFoam is missing (run Tools/build_content.sh once to make it): the ships make no wakes."));
		return false;
	}
	WakeInk = UMaterialInstanceDynamic::Create(Torn, this);
	WakeInk->SetTextureParameterValue(TEXT("Lace"), LaceOfSea());
	WakeInk->SetScalarParameterValue(TEXT("UnitsPerMetre"), static_cast<float>(UnitsPerMetre * FMath::Max(GetActorScale3D().X, 0.0001)));
	if (!WakeMesh)
	{
		WakeMesh = NewObject<UProceduralMeshComponent>(this);
		WakeMesh->SetupAttachment(Root);
		WakeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		WakeMesh->SetCastShadow(false);
		WakeMesh->bUseAsyncCooking = false;
		// (on the water, so under all that is drawn over it: the clouds' sheet and shadows, the smoke, the splashes. Over the
		// far sky and its haze, which lie behind it)
		WakeMesh->SetTranslucentSortPriority(-46);
		WakeMesh->RegisterComponent();
	}
	Wakes = MakeShared<FStageWakes>();
	Wakes->Sun = Wakes->Sky = -1.0;
	LightWakes(1.0, 1.0);
	return true;
}

void AAirStage::LightWakes(double Sun, double Sky)
{
	if (!Wakes.IsValid() || !WakeInk || (FMath::Abs(Sun - Wakes->Sun) < 0.01 && FMath::Abs(Sky - Wakes->Sky) < 0.01))
	{
		return;
	}
	Wakes->Sun = Sun;
	Wakes->Sky = Sky;
	// (the ink takes no light of its own: the sea battles' numbers under the same lamps, of which the sun gives white foam about
	// two thirds of its light; and the sky the water mirrors, with the water's own dark under it, as ASeaBattle::OpenFoam)
	const float Mirrored = static_cast<float>(Sky);
	WakeInk->SetScalarParameterValue(TEXT("Brightness"), static_cast<float>(0.98 * (0.67 * Sun + 0.33 * Sky)));
	WakeInk->SetVectorParameterValue(TEXT("SkyLight"), FLinearColor(0.57f * Mirrored, 0.62f * Mirrored, 0.71f * Mirrored, 1.0f));
	WakeInk->SetVectorParameterValue(TEXT("Deep"), FLinearColor(0.004f * Mirrored, 0.011f * Mirrored, 0.016f * Mirrored, 1.0f));
	LightHull(0.98 * (0.67 * Sun + 0.33 * Sky), FLinearColor(0.57f * Mirrored, 0.62f * Mirrored, 0.71f * Mirrored));
}

void AAirStage::WakeStruck(int32 Id, const FString& Strike)
{
	if (Wakes.IsValid())
	{
		Wakes->Fleet.Struck(Id, TCHAR_TO_UTF8(*Strike));
	}
}

void AAirStage::LayWakes(double Now)
{
	FStageWakes& W = *Wakes;
	const UWorld* Here = GetWorld();
	const APlayerController* Player = Here ? Here->GetFirstPlayerController() : nullptr;
	if (!Player || !Player->PlayerCameraManager || !WakeMesh)
	{
		return;
	}
	// (the board's metres: X east, the world's Y; Y north, the world's X)
	const FVector EyeLocal = GetActorTransform().InverseTransformPosition(Player->PlayerCameraManager->GetCameraLocation()) / UnitsPerMetre;
	const FVector WayLocal = GetActorTransform().InverseTransformVectorNoScale(Player->PlayerCameraManager->GetCameraRotation().Vector());
	const FVector Eye(EyeLocal.Y, EyeLocal.X, FMath::Max(EyeLocal.Z, 1.0)), Way(WayLocal.Y, WayLocal.X, WayLocal.Z);
	double Nearest = 1.0e9;
	W.At.clear();
	for (const TPair<int32, FShip>& Pair : Ships)
	{
		const FShip& Ship = Pair.Value;
		if (Ship.bHarbour || Ship.bDocked || Ship.bUnderWay)
		{
			continue;
		}
		if (Ship.SunkAt < 0.0 && !Ship.bGone)
		{
			W.Fleet.Join(Pair.Key, TCHAR_TO_UTF8(*Ship.Given.Class), Now); // (once; one laid later comes in then)
		}
		const double Off = FVector::Dist(Eye, FVector(Ship.Given.At.X, Ship.Given.At.Y, 0.0));
		if (Ship.bHidden || Off > 45000.0)
		{
			continue;
		}
		Nearest = FMath::Min(Nearest, Off);
		AirWakes::Berth& Lies = W.At.emplace_back();
		Lies.Key = Pair.Key;
		Lies.X = Ship.Given.At.X;
		Lies.Y = Ship.Given.At.Y;
		Lies.AheadX = FMath::Sin(Ship.Given.Face);
		Lies.AheadY = FMath::Cos(Ship.Given.Face);
		// (her hull's own beam: the model's is a carrier's flight deck, which hangs well out over the water)
		Lies.Long = Ship.Long;
		Lies.Beam = FMath::Min(Ship.Beam, AirFeed::HullOf(TCHAR_TO_UTF8(*Ship.Given.Class), TCHAR_TO_UTF8(*Ship.Given.Name), TCHAR_TO_UTF8(*Ship.Given.Nation)).Beam);
	}
	if (W.Told == 0 && !W.Fleet.Empty())
	{
		W.Told = 1;
		UE_LOG(LogTheater, Display, TEXT("Stage: the ships at sea make way: a wave at each one's bow and a wake behind her (AIR-SCENE.md item 196)."));
	}
	W.Fleet.Advance(Now);
	// (laid again once the water has gone by about a point of the picture at the nearest ship's distance; at once where the eye
	// has jumped or turned away, for the sheet is as fine as the last eye wanted it)
	// (and in every picture while the sea climbs a ship's side near the eye, or its foot and the foam would part: SetHullSea)
	// (and while it closes over one that goes down: SetClosing)
	const bool bEach = (HullWaves.IsValid() && HullAtSides()) || !W.Scene.Closings.empty();
	const double Step = bEach ? UE_DOUBLE_SMALL_NUMBER : FMath::Clamp(Nearest / 15000.0, 0.0, 0.4);
	if (FMath::Abs(Now - W.LaidAt) < Step && FVector::Dist(Eye, W.LaidFor) < 0.1 * Nearest && FVector::DotProduct(Way, W.LaidWay) > 0.97)
	{
		return;
	}
	W.LaidAt = Now;
	W.LaidFor = Eye;
	W.LaidWay = Way;
	W.Fleet.Lay(W.At, W.Scene);
	if (HullWaves.IsValid())
	{
		TellHull(W.Scene);
	}
	TellClosing(W.Scene);
	const FVector Sun = TowardSun();
	SeaFoam::Look By;
	By.EyeX = Eye.X;
	By.EyeY = Eye.Y;
	By.EyeZ = Eye.Z;
	By.WayX = Way.X;
	By.WayY = Way.Y;
	By.WayZ = Way.Z;
	By.HalfWide = FMath::DegreesToRadians(FMath::Clamp(static_cast<double>(Player->PlayerCameraManager->GetFOVAngle()), 2.0, 120.0) * 0.5);
	By.SunX = Sun.Y;
	By.SunY = Sun.X;
	By.SunZ = Sun.Z;
	SeaFoam::Lay(W.Scene, By, W.Sheet);
	const int32 Count = static_cast<int32>(W.Sheet.Points.size());
	if (Count == 0 || W.Sheet.Index.empty())
	{
		WakeMesh->ClearMeshSection(0);
		return;
	}
	auto Byte = [](float X) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(X * 255.0f), 0, 255)); };
	TArray<FVector> V, N;
	TArray<FVector2D> U, Asides;
	TArray<FColor> C;
	TArray<int32> T;
	V.Reserve(Count);
	N.Reserve(Count);
	U.Reserve(Count);
	Asides.Reserve(Count);
	C.Reserve(Count);
	T.Reserve(static_cast<int32>(W.Sheet.Index.size()));
	for (const SeaFoam::Point& P : W.Sheet.Points)
	{
		V.Add(BoardToLocal(FVector2D(P.X, P.Y), P.Z));
		N.Add(FVector::UpVector);
		U.Add(FVector2D(P.Sky, P.Lit));
		Asides.Add(FVector2D(P.AsideX, P.AsideY));
		C.Add(FColor(Byte(P.Fresh), Byte(P.Old), Byte(P.Water), 255));
	}
	for (const int32_t K : W.Sheet.Index)
	{
		T.Add(K);
	}
	WakeMesh->CreateMeshSection(0, V, T, N, U, Asides, TArray<FVector2D>(), TArray<FVector2D>(), C, TArray<FProcMeshTangent>(), false);
	WakeMesh->SetMaterial(0, WakeInk);
}

int32 AAirStage::BombOnOil(const FVector& WorldAt, TArray<TPair<FVector, float>>& OutBalls)
{
	if (!bRaised || !Effects)
	{
		return 0;
	}
	const double U = UnitsPerMetre;
	int32 Up = 0;
	for (int32 K = 0; K < Tanks.Num(); ++K)
	{
		const TArray<double>& Tank = Tanks[K];
		if (Tank.Num() < 5 || TanksAlight.Contains(K))
		{
			continue;
		}
		// (its roof's middle; the burst within its wall or 6 m of it: a 250 kg bomb's blast and splinters open a tank's
		// thin steel at that, and its oil goes up)
		const FVector Roof = StageToWorld(FVector(Tank[0], Tank[1], Tank[2] + Tank[4]));
		if (FVector::Dist2D(Roof, WorldAt) > (Tank[3] + 6.0) * U)
		{
			continue;
		}
		TanksAlight.Add(K);
		const float Across = static_cast<float>(FMath::Clamp(Tank[3] * 2.0, 15.0, 25.0));
		Effects->FuelBall(Roof, Across);
		Effects->Burn(Roof, static_cast<float>(Tank[3] * 2.0), 1800.0f);
		OutBalls.Add(TPair<FVector, float>(Roof, Across));
		++Up;
		UE_LOG(LogTheater, Display, TEXT("Air battle: an oil tank goes up (%d of %d alight), a fuel ball %.0f m across, %.0f m from the bomb."),
			TanksAlight.Num(), Tanks.Num(), Across, FVector::Dist2D(Roof, WorldAt) / U);
	}
	return Up;
}

void AAirStage::Advance(double Now)
{
	Clock = Now;
	// How each ship under way goes (Steer lays her; a leap, as where a run of pictures skips ahead, is no speed of hers).
	for (TPair<int32, FShip>& Pair : Ships)
	{
		FShip& Ship = Pair.Value;
		if (!Ship.bUnderWay || Now == Ship.GoesAt)
		{
			continue;
		}
		const FVector Here = GetActorTransform().TransformPosition(Ship.Base);
		const FVector Goes = Ship.GoesAt >= 0.0 && Now > Ship.GoesAt ? (Here - Ship.GoesFrom) / (Now - Ship.GoesAt) : FVector::ZeroVector;
		Ship.Goes = Goes.Size() < 40.0 * UnitsPerMetre ? Goes : FVector::ZeroVector;
		Ship.GoesFrom = Here;
		Ship.GoesAt = Now;
	}
	// The steps of each hit's look now due, played where she lies now.
	Looks.Advance(Now, Effects, [this](int32 Id, FShipLie& Lie)
	{
		const FShip* Ship = Ships.Find(Id);
		// (one hidden, SetShown, still lies where she is: what her looks lit rides on with her and goes under with her, as
		// on any boat dived, and is not left burning on the empty sea where she was hidden to mark her place)
		if (!Ship || Ship->bGone)
		{
			return false;
		}
		LieOf(*Ship, Lie);
		return true;
	});
	if (ScarredSteel() || bGunsOut)
	{
		LayScars(Now);
	}
	if (bRocking)
	{
		RockShips(Now);
	}
	if (Wakes.IsValid())
	{
		LayWakes(Now);
	}
	for (TPair<int32, FShip>& Pair : Ships)
	{
		MoveShip(Pair.Value, Now);
		RideWhole(Pair.Value);
		if (Pair.Value.Booms >= 0)
		{
			Explosions(Pair.Value, Now);
		}
	}
	if (Closing.IsValid())
	{
		StepClosing(Now); // (they lie where they are)
	}
	if (!bSeaEye)
	{
		DressSea(); // (tc.Speed.PlainSea; an air battle's is asked for once its eye is told, SeaSeenFrom)
	}
	ShowNearOrFar();
	if (FineShips.IsValid())
	{
		ShowFine();
	}
	if (HullWaves.IsValid())
	{
		DrawHull();
	}
	if (bGunsTurn)
	{
		TurnGuns(Now); // (after her form is chosen, which her pieces go by)
	}
	if (bFlags)
	{
		ShowFlags();
	}
	if (Crews.IsValid())
	{
		ShowCrews(Now);
	}
}

bool AAirStage::EyeNow(FEyeSeen& Out) const
{
	const UWorld* Here = GetWorld();
	const APlayerController* Player = Here ? Here->GetFirstPlayerController() : nullptr;
	if (!Player || !Player->PlayerCameraManager)
	{
		return false;
	}
	Player->GetViewportSize(Out.Wide, Out.Tall);
	if (EyeCut)
	{
		Out.At = EyeCut->At;
		Out.Ahead = EyeCut->Ahead;
		Out.Lens = EyeCut->Lens;
		return true;
	}
	Out.At = Player->PlayerCameraManager->GetCameraLocation();
	Out.Ahead = Player->PlayerCameraManager->GetCameraRotation().Vector();
	Out.Lens = Player->PlayerCameraManager->GetFOVAngle();
	return true;
}

void AAirStage::CutTo(const FVector& Eye, const FVector& Ahead, double Lens, double Now, int32 Id, const TArray<TPair<int32, FVector>>& Aims)
{
	FEyeSeen Seen;
	Seen.At = Eye;
	Seen.Ahead = Ahead;
	Seen.Lens = Lens;
	EyeCut = &Seen;
	ShowNearOrFar();
	if (FineShips.IsValid())
	{
		ShowFine();
	}
	if (bGunsTurn)
	{
		GunsChosenAt = -1.0; // (others are the nearest now)
		TurnGuns(Now);
		GunsAreOn(Id, Aims, Now);
	}
	if (Crews.IsValid())
	{
		ShowCrews(Now); // (after her guns, which her men stand by)
	}
	EyeCut = nullptr;
}

void AAirStage::ShowNearOrFar()
{
	// Each ship with the modeller's two models shows the near one while the camera is within about 15 of her lengths
	// (a destroyer 1.7 km, a submarine 1 km), the far one past it, with a tenth either way so that she does not flicker
	// between them at the edge.
	FEyeSeen Seen;
	if (!EyeNow(Seen))
	{
		return;
	}
	const FVector Eye = Seen.At;
	for (TPair<int32, FShip>& Pair : Ships)
	{
		FShip& Ship = Pair.Value;
		if (!Ship.bTwoMeshes || !Ship.Hull || Ship.bGone || Ship.bHidden)
		{
			continue;
		}
		const double Off = FVector::Dist(Eye, Ship.Hull->GetComponentLocation()) / UnitsPerMetre;
		const double Edge = FMath::Clamp(Ship.Long * 15.0, 800.0, 3500.0);
		const bool bNear = Ship.bNearShown ? Off < Edge * 1.1 : Off < Edge * 0.9;
		if (bNear != Ship.bNearShown)
		{
			Ship.Hull->SetMeshSectionVisible(0, bNear);
			Ship.Hull->SetMeshSectionVisible(1, !bNear);
			Ship.bNearShown = bNear;
			// (her guns drawn on their own likewise; one with no far model of its own is in her far hull's, stowed)
			for (FShip::FGun& Gun : Ship.Guns)
			{
				for (UMeshComponent* Piece : { Gun.Mount.Get(), Gun.Barrel.Get() })
				{
					if (UProceduralMeshComponent* Mesh = Cast<UProceduralMeshComponent>(Piece))
					{
						Mesh->SetMeshSectionVisible(0, bNear);
						if (Gun.bFar)
						{
							Mesh->SetMeshSectionVisible(1, !bNear);
						}
					}
				}
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// The finer ships (22 December: Battle/ShipFineMesh, Battle/ShipFineCore).

void AAirStage::SetFineShips(bool bOn, int32 NearMost, bool bAtOnce, bool bWorn, bool bScarred, bool bPlated)
{
	for (TObjectPtr<UShipFineComponent>& Part : FineParts)
	{
		if (Part)
		{
			Part->DestroyComponent();
		}
	}
	FineParts.Reset();
	DropCrews(); // (they stand on these: SetCrews after this)
	SetGunsTurn(false); // (likewise)
	FineShips.Reset();
	FineLimits = ShipFineCore::Limits();
	FineLimits.NearMost = FMath::Clamp(NearMost, 0, 16);
	bFineAtOnce = bAtOnce;
	WornInk = nullptr;
	bWornSteel = bWorn;
	bScarredSteel = bScarred;
	bPlatedSteel = bPlated;
	if (bOn && (bWorn || bScarred || bPlated || bSeaLitSteel))
	{
		WornInk = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_ShipSteel.M_ShipSteel"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!WornInk)
		{
			UE_LOG(LogTheater, Warning, TEXT("Stage: M_ShipSteel is missing (Tools/build_content.py makes it, TC_REBUILD=M_ShipSteel): the ships keep their plain steel."));
		}
	}
	Looks.KeepMarks(ScarredSteel());
	if (bOn)
	{
		FineShips = MakeShared<FShipFineStore>(UnitsPerMetre, ShipPaint, Frost, WornInk != nullptr, SeaLitSteel());
	}
}

bool AAirStage::PaintDecksForTheAir()
{
	if (FineShips.IsValid())
	{
		FineShips->PaintForTheAir();
	}
	return FineShips.IsValid();
}

UMaterialInterface* AAirStage::FineInk(int32 Id, const FString& Name, double Long)
{
	if (!WornInk)
	{
		return SteelInk;
	}
	const ShipGritCore::Worn Worn = ShipGritCore::WornOf(Id);
	UMaterialInstanceDynamic* Hers = UMaterialInstanceDynamic::Create(WornInk, this);
	Hers->SetScalarParameterValue(TEXT("Her"), Worn.Her);
	Hers->SetScalarParameterValue(TEXT("Strong"), !bWornSteel ? 0.0f : Frost.On() ? 0.35f * Worn.Strong : Worn.Strong); // (ice lies over most of it)
	Hers->SetScalarParameterValue(TEXT("UnitsPerMetre"), static_cast<float>(UnitsPerMetre));
	if (PlatedSteel())
	{
		// (as fitted to her own model, so that no lap runs through a row of her portholes; ice fills the most of it)
		const ShipPlateCore::Laid& Plates = ShipPlateCore::Of(std::string(TCHAR_TO_UTF8(*Name)));
		const ShipPlateCore::Four Laid = ShipPlateCore::PlatesOf(Plates, Frost.On() ? 0.5f : 1.0f, Long), Strakes = ShipPlateCore::StrakesOf(Plates);
		Hers->SetVectorParameterValue(TEXT("Plates"), FLinearColor(Laid.X, Laid.Y, Laid.Z, Laid.W));
		Hers->SetVectorParameterValue(TEXT("Strakes"), FLinearColor(Strakes.X, Strakes.Y, Strakes.Z, Strakes.W));
	}
	if (SeaLitSteel())
	{
		Hers->SetScalarParameterValue(TEXT("SeaLong"), static_cast<float>(0.5 * Long)); // (without it the ink lays neither light nor wet)
		TellSeaLight(*Hers, Name);
	}
	return Hers;
}

void AAirStage::TellSeaLight(UMaterialInstanceDynamic& Hers, const FString& Name) const
{
	const FShipFineHead* Head = FineShips.IsValid() ? FineShips->Head(Name) : nullptr;
	const double Key[3] = { SeaKey.R, SeaKey.G, SeaKey.B };
	const ShipSeaCore::Four Light = ShipSeaCore::LightOf(Key, SeaSun.Z, std::string(TCHAR_TO_UTF8(*Name))), Glow = ShipSeaCore::GlowOf(Key, SeaSun.Z, Head && Head->Beam > 1.0 ? Head->Beam : 20.0);
	Hers.SetVectorParameterValue(TEXT("SeaSun"), FLinearColor(static_cast<float>(SeaSun.X), static_cast<float>(SeaSun.Y), static_cast<float>(SeaSun.Z), 0.0f));
	Hers.SetVectorParameterValue(TEXT("SeaLight"), FLinearColor(Light.X, Light.Y, Light.Z, Light.W));
	Hers.SetVectorParameterValue(TEXT("SeaGlow"), FLinearColor(Glow.X, Glow.Y, Glow.Z, Glow.W));
}

void AAirStage::SeaLitBy(const UDirectionalLightComponent* Sun)
{
	if (!SeaLitSteel() || !Sun)
	{
		return;
	}
	const FVector Toward = -Sun->GetForwardVector();
	const FLinearColor Lamp = Sun->GetLightColor() * (Sun->bUseTemperature ? FLinearColor::MakeFromColorTemperature(Sun->Temperature) : FLinearColor::White) * Sun->Intensity;
	const FLinearColor Key(Lamp.R * static_cast<float>(ShipSeaCore::AirLeaves(0, Toward.Z)), Lamp.G * static_cast<float>(ShipSeaCore::AirLeaves(1, Toward.Z)), Lamp.B * static_cast<float>(ShipSeaCore::AirLeaves(2, Toward.Z)));
	// (the ships' inks are told again only where a step would be seen: a fiftieth of its light, a quarter of a degree of its way)
	if (Key.Equals(SeaKey, 0.02f * FMath::Max(0.05f, FMath::Max3(SeaKey.R, SeaKey.G, SeaKey.B))) && FVector::DotProduct(Toward, SeaSun) > 0.99999)
	{
		return;
	}
	SeaKey = Key;
	SeaSun = Toward;
	for (const TPair<int32, FShip>& Pair : Ships)
	{
		const FShip& Ship = Pair.Value;
		if (UMaterialInstanceDynamic* Hers = Ship.Hull && !Ship.FineName.IsEmpty() ? Cast<UMaterialInstanceDynamic>(Ship.Hull->GetMaterial(0)) : nullptr)
		{
			TellSeaLight(*Hers, Ship.FineName);
		}
	}
}

void AAirStage::LayScars(double Now)
{
	const double U = UnitsPerMetre;
	for (const FShipLooks::FMark& Left : Looks.TakeMarks())
	{
		FShip* Ship = Ships.Find(Left.Ship);
		if (!Ship || !Ship->Hull || Ship->FineName.IsEmpty())
		{
			continue;
		}
		const std::string Row(TCHAR_TO_UTF8(*Left.Row));
		const ShipScarCore::Size Burst = ShipScarCore::BurstOf(Row, Left.bHolds, Left.Chance);
		const bool bFire = Left.What == FShipLooks::FMark::EWhat::Fire;
		const ShipScarCore::Size Size = bFire ? ShipScarCore::FireOf(Left.Across) : Left.What == FShipLooks::FMark::EWhat::Torpedo ? ShipScarCore::TorpedoOf(Left.Chance)
			: Left.What == FShipLooks::FMark::EWhat::Side ? ShipScarCore::EntryOf(Burst) : Burst;
		const double Spreads = bFire ? ShipScarCore::FireSpreads : 0.0;
		// (the ink's own frame: her bow and her right hand plus, where the model has them minus)
		auto Take = [&](int32 Piece, const FVector& Mine, const ShipScarCore::Size& Of)
		{
			Ship->Scars.Take(static_cast<float>(-Mine.X), static_cast<float>(-Mine.Y), static_cast<float>(Mine.Z), Piece, Of, Now, Spreads);
		};
		// One on a turret is the turret's, and turns with it: there from its own pivot, and soot alone on the deck round it.
		int32 House = INDEX_NONE;
		FVector OnHouse = FVector::ZeroVector;
		for (int32 K = 0; K < Ship->Guns.Num() && House == INDEX_NONE && (bFire || Left.What == FShipLooks::FMark::EWhat::Burst); ++K)
		{
			if (const UMeshComponent* Mount = Ship->Guns[K].Mount.Get())
			{
				const FVector Pivot = Mount->GetRelativeLocation() / U;
				const FBox Box = Mount->CalcBounds(FTransform::Identity).GetBox();
				const float Low[3] = { static_cast<float>(Box.Min.X / U), static_cast<float>(Box.Min.Y / U), static_cast<float>(Box.Min.Z / U + Pivot.Z) };
				const float High[3] = { static_cast<float>(Box.Max.X / U), static_cast<float>(Box.Max.Y / U), static_cast<float>(Box.Max.Z / U + Pivot.Z) };
				OnHouse = FVector(Left.Mine.X - Pivot.X, Left.Mine.Y - Pivot.Y, Left.Mine.Z);
				House = ShipScarCore::OnHouse(static_cast<float>(OnHouse.X), static_cast<float>(OnHouse.Y), static_cast<float>(OnHouse.Z), Low, High) ? K : INDEX_NONE;
			}
		}
		if (bGunsOut && Left.What == FShipLooks::FMark::EWhat::Burst)
		{
			GunsStruckBy(*Ship, Left.Row, Left.Mine, House);
		}
		if (!ScarredSteel())
		{
			continue;
		}
		if (House != INDEX_NONE)
		{
			Take(ShipScarCore::HouseOf(House), OnHouse, Size);
		}
		Take(0, Left.Mine, House != INDEX_NONE ? ShipScarCore::RoundOf(Size) : Size);
	}
	for (TPair<int32, FShip>& Pair : Ships)
	{
		FShip& Ship = Pair.Value;
		if (Ship.Scars.Num() == 0 || Ship.bGone || !Ship.Hull || !Ship.Scars.Stir(Now))
		{
			continue;
		}
		if (UMaterialInstanceDynamic* Hers = Cast<UMaterialInstanceDynamic>(Ship.Hull->GetMaterial(0)))
		{
			for (int32 K = 0; K < Ship.Scars.Num(); ++K)
			{
				const ShipScarCore::Four Of = Ship.Scars.Of(K);
				Hers->SetVectorParameterValue(FName(TEXT("Scar"), K + 1), FLinearColor(Of.X, Of.Y, Of.Z, Of.W)); // ("Scar_0" on)
			}
		}
	}
}

bool AAirStage::LayFine(FShip& Ship)
{
	// (where the older ships are asked for, "-TheaterOldShips", ShipFileOf names none and nor does this)
	const FString Older = StageParts::ShipFileOf(Ship.Given);
	if (!FineShips.IsValid() || Older.IsEmpty())
	{
		return false;
	}
	const std::string Class(TCHAR_TO_UTF8(*Ship.Given.Class)), Nation(TCHAR_TO_UTF8(*Ship.Given.Nation)), OlderName(TCHAR_TO_UTF8(*FPaths::GetCleanFilename(Older)));
	auto Has = [](const std::string& Asked)
	{
		return FShipFineStore::Has(FString(UTF8_TO_TCHAR(Asked.c_str())));
	};
	// (a named ship, the air battles' at Oahu and Midway, has a size of her own, and a finer model is never stretched: hers, or
	// one of her size, or the older one fitted to her. A fleet action's ships have no names)
	const std::string Called(TCHAR_TO_UTF8(*Ship.Given.Name));
	const AirFeed::HullSize Real = AirFeed::HullOf(Class, Called, Nation);
	const std::string Hers = Called.empty() ? ShipFineCore::NameFor(Class, Nation, Ship.Given.Id, OlderName, Has)
		: ShipFineCore::NameForNamed(Called, Class, Nation, Ship.Given.Id, OlderName, Real.Long, Real.Beam, Has, [this](const std::string& Asked)
		{
			const FShipFineHead* Of = FineShips->Head(FString(UTF8_TO_TCHAR(Asked.c_str())));
			return Of ? std::pair<double, double>(Of->Long, Of->Beam) : std::pair<double, double>(0.0, 0.0);
		});
	const FString Name(UTF8_TO_TCHAR(Hers.c_str()));
	const FShipFineHead* Head = Name.IsEmpty() ? nullptr : FineShips->Head(Name);
	const TSharedPtr<FShipFineShape, ESPMode::ThreadSafe> Mid = Head ? FineShips->Shape(Name, ShipFineCore::Form::Mid, true, Ship.Given.Id, Ship.Given.Face, Clock) : nullptr;
	if (!Mid.IsValid() || !FineShips->Shape(Name, ShipFineCore::Form::Far, true, Ship.Given.Id, Ship.Given.Face, Clock).IsValid())
	{
		return false;
	}
	const double U = UnitsPerMetre;
	// Her hull, empty: what is moved, asked where she lies and stood on, as an older ship's is.
	UProceduralMeshComponent* Hull = NewObject<UProceduralMeshComponent>(this);
	Hull->SetupAttachment(Root);
	Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hull->SetCastShadow(true);
	Hull->RegisterComponent();
	UMaterialInterface* HerInk = FineInk(Ship.Given.Id, Name, Head->Long);
	Hull->SetMaterial(0, HerInk); // (for her halves, if she breaks in two: Sink)
	ShipMeshes.Add(Hull);
	auto Part = [this, &Mid, HerInk](USceneComponent* Holder, const FVector& At, int32 First, int32 Last)
	{
		UShipFineComponent* Piece = NewObject<UShipFineComponent>(this);
		Piece->SetupAttachment(Holder);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCastShadow(true);
		Piece->SetRelativeLocation(At);
		Piece->SetMaterial(0, HerInk);
		Piece->Draw(Mid, First, Last);
		Piece->RegisterComponent();
		FineParts.Add(Piece);
		return Piece;
	};
	Ship.Hull = Hull;
	Ship.File = TEXT("Ships/Fine/") + Name; // (her sockets, from her own small file)
	Ship.Stretch = FVector::OneVector;
	Ship.bTwoMeshes = false;
	Ship.FineName = Name;
	Ship.FineForm = ShipFineCore::Form::Mid;
	Ship.FineHull = Part(Hull, FVector::ZeroVector, 0, 0);
	const FVector Size = Head->Most - Head->Least;
	Ship.Long = FMath::Max(Size.X, 10.0);
	Ship.Beam = FMath::Max(Size.Y, 4.0);
	Ship.High = FMath::Max(Head->Most.Z, 3.0);
	// Her turrets: each house on her at its own pivot, its guns on it at theirs.
	Ship.Guns.Reset();
	for (int32 K = 0; K < Head->Turrets.Num(); ++K)
	{
		const FShipFineTurret& Of = Head->Turrets[K];
		FShip::FGun& Gun = Ship.Guns.AddDefaulted_GetRef();
		Gun.Part = Of.Name;
		Gun.Mount = Part(Hull, Of.Pivot * U, 1 + 2 * K, 1 + 2 * K);
		Gun.BarrelAt = (Of.GunPivot - Of.Pivot) * U;
		Gun.Barrel = Part(Gun.Mount.Get(), Gun.BarrelAt, 2 + 2 * K, 2 + 2 * K);
		Gun.TurnAxis = Of.TurnAxis;
		Gun.Rest = Of.Rest;
		Gun.Least = Of.Least;
		Gun.Most = Of.Most;
		Gun.LiftAxis = Of.LiftAxis;
		Gun.LiftLeast = Of.LiftLeast;
		Gun.LiftMost = Of.LiftMost;
		Gun.Slide = Of.Slide;
		Gun.SlideMost = Of.SlideMost;
		for (const FVector& Muzzle : Of.Muzzles)
		{
			Gun.Muzzles.Add((Muzzle - Of.GunPivot) * U);
		}
		if (Gun.Muzzles.Num() > 0)
		{
			// (they run back along their own length: the way they point is the other way)
			Gun.Muzzle = Gun.Muzzles[0];
			Gun.Bore = Gun.Slide.IsNearlyZero() ? Gun.Muzzle.GetSafeNormal() : -Gun.Slide;
			Gun.bMuzzle = !Gun.Bore.IsNearlyZero();
		}
	}
	StageParts::SocketFunnels(Ship.File, Ship.Given.Class, Ship.Stretch, U, FunnelsOf.FindOrAdd(Ship.Given.Id));
	UE_LOG(LogTheater, Log, TEXT("Stage: ship %d (%s:%s) drawn as %s, %d funnels, %d turrets."), Ship.Given.Id, *Ship.Given.Class, *Ship.Given.Nation, *Ship.File,
		FunnelsOf[Ship.Given.Id].Num(), Ship.Guns.Num());
	if (Crews.IsValid())
	{
		LayCrew(Ship); // (before her near form is asked for)
	}
	if (bGunsTurn)
	{
		LayTurningGuns(Ship); // (likewise)
	}
	return true;
}

bool AAirStage::DrawFine(FShip& Ship, ShipFineCore::Form Which)
{
	const TSharedPtr<FShipFineShape, ESPMode::ThreadSafe> Shape = FineShips->Shape(Ship.FineName, Which, Which != ShipFineCore::Form::Near || bFineAtOnce, Ship.Given.Id, Ship.Given.Face, Clock);
	if (!Shape.IsValid() || !Ship.FineHull)
	{
		return false;
	}
	Ship.FineHull->Draw(Shape, 0, 0);
	for (int32 K = 0; K < Ship.Guns.Num(); ++K)
	{
		FShip::FGun& Gun = Ship.Guns[K];
		// (far off a turret and its guns are one piece, about the turret's own pivot: the guns level, one drawing in place of two)
		if (UShipFineComponent* Mount = Cast<UShipFineComponent>(Gun.Mount.Get()))
		{
			Mount->Draw(Shape, 1 + 2 * K, Which == ShipFineCore::Form::Far ? 2 + 2 * K : 1 + 2 * K);
		}
		if (UShipFineComponent* Barrel = Which == ShipFineCore::Form::Far ? nullptr : Cast<UShipFineComponent>(Gun.Barrel.Get()))
		{
			Barrel->Draw(Shape, 2 + 2 * K, 2 + 2 * K);
		}
	}
	Ship.FineForm = Which;
	return true;
}

void AAirStage::ShowFine()
{
	FEyeSeen Now;
	if (!EyeNow(Now))
	{
		return;
	}
	FineShips->Tidy(FPlatformTime::Seconds());
	const FVector Eye = Now.At, Ahead = Now.Ahead;
	const double Lens = Now.Lens;
	const int32 Wide = Now.Wide;
	std::vector<ShipFineCore::Seen> Seen;
	for (const TPair<int32, FShip>& Pair : Ships)
	{
		const FShip& Ship = Pair.Value;
		if (!Ship.FineHull || !Ship.Hull || Ship.bGone || Ship.bHidden)
		{
			continue;
		}
		const FVector To = Ship.Hull->GetComponentLocation() - Eye;
		ShipFineCore::Seen& Her = Seen.emplace_back();
		Her.Key = Pair.Key;
		Her.Now = Ship.FineForm;
		Her.Pixels = ShipFineCore::PixelsLong(Ship.Long, To.Size() / UnitsPerMetre, Wide > 0 ? Wide : 1440.0, Lens);
		if (FVector::DotProduct(To, Ahead) < 0.0 && To.Size() > Ship.Long * UnitsPerMetre)
		{
			Her.Pixels *= 0.25; // (behind the eye: she takes no nearest form from one in the picture)
		}
		Her.bNearReady = bFineAtOnce || FineShips->InHand(Ship.FineName, ShipFineCore::Form::Near, Pair.Key);
	}
	// (Speed: tc.Speed.PictureSizes. Her pixels above are the window's; in a fine window filled from a picture of half
	// its lines her middle form begins where it would in a plain window of the picture's size, and never later than a
	// little before her nearest form is fetched. The nearest form keeps the window's measure, where a change would show
	// on small ships. At a share of 1, as it comes, the limits are the stage's own.)
	ShipFineCore::Limits LimitsNow = FineLimits;
	const double DrawnShare = TheaterSpeed::PictureShare();
	if (DrawnShare < 1.0 && FineLimits.MidFrom > 0.0)
	{
		LimitsNow.MidFrom = FMath::Min(FineLimits.MidFrom / DrawnShare, 0.9 * FineLimits.NearFetch);
		LimitsNow.MidKeep = LimitsNow.MidFrom * FineLimits.MidKeep / FineLimits.MidFrom;
	}
	ShipFineCore::Choose(Seen, LimitsNow);
	for (const ShipFineCore::Seen& Her : Seen)
	{
		FShip& Ship = Ships[Her.Key];
		if ((Her.bFetch || Her.Key == AtHand) && !bFineAtOnce)
		{
			FineShips->Shape(Ship.FineName, ShipFineCore::Form::Near, false, Her.Key, Ship.Given.Face, Clock); // (asked for, or kept in hand)
		}
		if (Her.Want != Ship.FineForm)
		{
			DrawFine(Ship, Her.Want);
		}
	}
	// What of each is shown: her parts as her hull is, and in the far form no barrels of their own.
	for (TPair<int32, FShip>& Pair : Ships)
	{
		FShip& Ship = Pair.Value;
		if (!Ship.FineHull)
		{
			continue;
		}
		const bool bSeen = !Ship.bGone && !Ship.bHidden;
		if (Ship.FineHull->GetVisibleFlag() != bSeen)
		{
			Ship.FineHull->SetVisibility(bSeen);
		}
		for (FShip::FGun& Gun : Ship.Guns)
		{
			const bool bBarrel = bSeen && Ship.FineForm != ShipFineCore::Form::Far;
			if (Gun.Mount && Gun.Mount->GetVisibleFlag() != bSeen)
			{
				Gun.Mount->SetVisibility(bSeen);
			}
			if (Gun.Barrel && Gun.Barrel->GetVisibleFlag() != bBarrel)
			{
				Gun.Barrel->SetVisibility(bBarrel);
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// The flags (23 December: Battle/SeaFlags, the cloth; Campaign/CampaignFlags, the pictures).

void AAirStage::SetFlags(bool bOn, const FVector2D& Breeze)
{
	for (TPair<FString, TObjectPtr<UProceduralMeshComponent>>& Pair : FlagMeshes)
	{
		if (Pair.Value)
		{
			Pair.Value->DestroyComponent();
		}
	}
	FlagMeshes.Reset();
	bFlags = bOn;
	FlagBreeze = Breeze;
	FlagsAt = -1.0;
	for (TPair<int32, FShip>& Pair : Ships)
	{
		Pair.Value.bFlagSought = false;
	}
}

void AAirStage::ShowFlags()
{
	const double U = UnitsPerMetre, Took = FlagsAt >= 0.0 ? Clock - FlagsAt : 0.0;
	FlagsAt = Clock;
	const UWorld* Here = GetWorld();
	// (a battle run fast or skipped ahead does not make the cloth beat faster than the eye can follow)
	const double Beat = FMath::Clamp(Took, 0.0, 1.6 * FMath::Clamp(Here ? static_cast<double>(Here->GetDeltaSeconds()) : 0.0, 0.0, 0.1));
	const double WindYaw = FMath::DegreesToRadians(HeadingToYaw(FMath::DegreesToRadians(SeaDownwind) - StageTurn));
	const FVector Wind = SeaWind > 0.0 ? FVector(FMath::Cos(WindYaw) * SeaWind, FMath::Sin(WindYaw) * SeaWind, 0.0) : FVector(FlagBreeze.X, FlagBreeze.Y, 0.0);
	// The eye, to leave out a flag too far off to be a point in the picture.
	const APlayerController* Player = Here ? Here->GetFirstPlayerController() : nullptr;
	const APlayerCameraManager* Camera = Player ? Player->PlayerCameraManager.Get() : nullptr;
	const FVector Eye = Camera ? GetActorTransform().InverseTransformPosition(Camera->GetCameraLocation()) : FVector::ZeroVector;
	const double Lens = Camera ? Camera->GetFOVAngle() : 60.0;
	int32 Wide = 0, Tall = 0;
	if (Player)
	{
		Player->GetViewportSize(Wide, Tall);
	}
	TMap<FString, TArray<FShip*>> Flown;
	for (TPair<int32, FShip>& Pair : Ships)
	{
		FShip& Ship = Pair.Value;
		if (!Ship.Hull || (Ship.bFlagSought && Ship.FlagAt.Fly <= 0.0))
		{
			continue;
		}
		if (!Ship.bFlagSought)
		{
			Ship.bFlagSought = true;
			Ship.FlagAt = SeaFlags::Spot();
			const std::string Class(TCHAR_TO_UTF8(*Ship.Given.Class));
			const FVector* Socket = Ship.File.IsEmpty() || !SeaFlags::Flies(Class) ? nullptr : StageParts::SocketsOf(Ship.File).Find(TEXT("ensign"));
			if (!Socket)
			{
				continue;
			}
			const FVector At = *Socket * Ship.Stretch;
			Ship.FlagAt = SeaFlags::HoistOf(Class, Ship.Long, SeaFlags::P3{ At.X, At.Y, At.Z }, DecksOf(Ship));
			Ship.Flag = UTF8_TO_TCHAR(SeaFlags::FlagOf(std::string(TCHAR_TO_UTF8(*Ship.Given.Nation)), Class).c_str());
			Ship.FlagCloth = SeaFlags::Cloth();
			Ship.FlagCloth.Seed = static_cast<uint32>(Pair.Key) * 7919u + 17u;
			Ship.FlagWas = Ship.Base;
			Ship.FlagWay = FVector::ZeroVector;
		}
		if (Took > 0.0001)
		{
			Ship.FlagWay = ((Ship.Base - Ship.FlagWas) / (U * Took)).GetClampedToMaxSize2D(40.0);
			Ship.FlagWas = Ship.Base;
		}
		// (a ship the water goes past, SetWakes: the way she makes by her wake)
		const double Makes = Wakes.IsValid() ? Wakes->Fleet.SpeedOf(Pair.Key) : 0.0;
		const FVector Over = Ship.FlagWay + FVector(FMath::Cos(Ship.Given.Face), FMath::Sin(Ship.Given.Face), 0.0) * Makes;
		SeaFlags::Step(Ship.FlagCloth, Wind.X - Over.X, Wind.Y - Over.Y, Ship.FlagAt.Fly, Beat);
		Flown.FindOrAdd(Ship.Flag).Add(&Ship);
	}
	constexpr int32 Each = SeaFlags::Points;
	float At[Each * 3], Facing[Each * 3], Shade[Each];
	for (TPair<FString, TArray<FShip*>>& Pair : Flown)
	{
		TArray<FVector> Points, Normals;
		TArray<FVector2D> Places;
		TArray<FColor> Colours;
		Points.SetNumUninitialized(Pair.Value.Num() * Each);
		Normals.SetNumUninitialized(Points.Num());
		Places.SetNumUninitialized(Points.Num());
		Colours.SetNumUninitialized(Points.Num());
		bool bAny = false;
		for (int32 F = 0; F < Pair.Value.Num(); ++F)
		{
			const FShip& Ship = *Pair.Value[F];
			const SeaFlags::Spot& Spot = Ship.FlagAt;
			// (on her hull as it is drawn: leaning, settling, or on the half of her that has parted)
			const USceneComponent* On = Ship.Fore && Spot.Head.X < Ship.Cut * Ship.Long ? Ship.Fore.Get() : Ship.Hull.Get();
			const FTransform Hers = On->GetRelativeTransform();
			const FVector Head = Hers.TransformPosition(FVector(Spot.Head.X, Spot.Head.Y, Spot.Head.Z) * U), Up = Hers.TransformVectorNoScale(FVector::UpVector);
			const double Pixels = ShipFineCore::PixelsLong(Spot.Fly, FVector::Dist(Eye, Head) / U, Wide > 0 ? Wide : 1440.0, Lens);
			const double Torn = FMath::Clamp(0.05 + 0.05 * Ship.Hits, 0.0, 0.55);
			const bool bSeen = !Ship.bGone && !Ship.bHidden && Pixels >= 1.0;
			bAny |= bSeen;
			if (bSeen)
			{
				const FVector From = Head / U;
				SeaFlags::Lay(Ship.FlagCloth, SeaFlags::P3{ From.X, From.Y, From.Z }, SeaFlags::P3{ Up.X, Up.Y, Up.Z }, Spot.Hoist, Spot.Fly, Torn, At, Facing, Shade);
			}
			for (int32 K = 0; K < Each; ++K)
			{
				const int32 Point = F * Each + K;
				Points[Point] = bSeen ? FVector(At[3 * K], At[3 * K + 1], At[3 * K + 2]) * U : Head; // (none: folded up to one point)
				Normals[Point] = bSeen ? FVector(Facing[3 * K], Facing[3 * K + 1], Facing[3 * K + 2]) : FVector::UpVector;
				float PictureU = 0.0f, PictureV = 0.0f;
				SeaFlags::Picture(Ship.FlagCloth, Torn, K % (SeaFlags::Along + 1), K / (SeaFlags::Along + 1), PictureU, PictureV);
				Places[Point] = FVector2D(PictureU, PictureV);
				const uint8 Light = bSeen ? static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Shade[K] * 255.0f), 0, 255)) : 255;
				Colours[Point] = FColor(Light, Light, Light, 255);
			}
		}
		TObjectPtr<UProceduralMeshComponent>& Mesh = FlagMeshes.FindOrAdd(Pair.Key);
		if (!Mesh)
		{
			UMaterialInterface* Cloth = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Flag.M_Flag"));
			if (!Cloth)
			{
				UE_LOG(LogTheater, Warning, TEXT("Stage: M_Flag is missing (run Tools/build_content.sh): the ships fly no flags."));
				bFlags = false;
				return;
			}
			UMaterialInstanceDynamic* Ink = UMaterialInstanceDynamic::Create(Cloth, this);
			TArray<FLinearColor> Pixels;
			CampaignFlags::PaintAtSea(Pair.Key, FLinearColor(0.4f, 0.4f, 0.4f), Pixels);
			Ink->SetTextureParameterValue(TEXT("Flag"), CampaignFlags::MakeTexture(Pixels, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("ShipFlag"))));
			// (lit by the battle's own sun and sky, with only a little light of its own, as thin cloth lets some through; and
			// weathered: the table's flags carry half their light themselves, to be read on the map)
			Ink->SetScalarParameterValue(TEXT("Glow"), 0.10f);
			Ink->SetScalarParameterValue(TEXT("Fade"), 0.10f);
			Ink->SetScalarParameterValue(TEXT("Roughness"), 0.9f);
			Mesh = NewObject<UProceduralMeshComponent>(this);
			Mesh->SetupAttachment(Root);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCastShadow(false);
			Mesh->RegisterComponent();
			Mesh->SetMaterial(0, Ink);
			UE_LOG(LogTheater, Log, TEXT("Stage: the flag \"%s\" on %d ships."), *Pair.Key, Pair.Value.Num());
		}
		const FProcMeshSection* Section = Mesh->GetProcMeshSection(0);
		// (none of them near enough to be a point of the picture, as from a raid's height all battle long: nothing sent or drawn)
		if (Section && Mesh->IsVisible() != bAny)
		{
			Mesh->SetVisibility(bAny);
		}
		if (Section && !bAny)
		{
			continue;
		}
		if (Section && Section->ProcVertexBuffer.Num() == Points.Num())
		{
			Mesh->UpdateMeshSection(0, Points, Normals, Places, Colours, TArray<FProcMeshTangent>());
		}
		else
		{
			TArray<int32> Triangles;
			Triangles.Reserve(Pair.Value.Num() * SeaFlags::Corners);
			uint32_t Corners[SeaFlags::Corners];
			for (int32 F = 0; F < Pair.Value.Num(); ++F)
			{
				SeaFlags::Triangles(static_cast<uint32_t>(F * Each), Corners);
				for (const uint32_t Corner : Corners)
				{
					Triangles.Add(static_cast<int32>(Corner));
				}
			}
			Mesh->CreateMeshSection(0, Points, Triangles, Normals, Places, Colours, TArray<FProcMeshTangent>(), false);
		}
	}
}

bool AAirStage::Turrets(int32 Id, TArray<FStageTurret>& Out) const
{
	Out.Reset();
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->FineHull)
	{
		return false;
	}
	for (const FShip::FGun& Gun : Ship->Guns)
	{
		FStageTurret& Each = Out.AddDefaulted_GetRef();
		Each.Mount = Gun.Part;
		Each.Rest = Gun.Rest;
		Each.Least = Gun.Least;
		Each.Most = Gun.Most;
		Each.LiftLeast = Gun.LiftLeast;
		if (const UMeshComponent* Mount = Gun.Mount.Get())
		{
			// (her frame has her bow toward -X and her starboard toward -Y)
			const FVector Pivot = Mount->GetRelativeLocation() / UnitsPerMetre;
			Each.Fore = -Pivot.X;
			Each.Right = -Pivot.Y;
			Each.Up = Pivot.Z + Mount->CalcBounds(FTransform::Identity).GetBox().Max.Z / UnitsPerMetre;
		}
	}
	return Out.Num() > 0;
}

bool AAirStage::TurretMuzzles(int32 Id, const FString& Mount, TArray<FVector>& OutWorld, FVector& OutBore, bool& bOutNear) const
{
	OutWorld.Reset();
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->FineHull || Ship->bGone || Ship->SunkAt >= 0.0 || Ship->bHidden)
	{
		return false;
	}
	const FShip::FGun* Gun = Ship->Guns.FindByPredicate([&Mount](const FShip::FGun& Each) { return Each.Part == Mount && Each.bMuzzle && Each.Barrel; });
	if (!Gun)
	{
		return false;
	}
	const FTransform Barrel = Gun->Barrel->GetComponentTransform();
	for (const FVector& Muzzle : Gun->Muzzles)
	{
		OutWorld.Add(Barrel.TransformPosition(Muzzle));
	}
	OutBore = Barrel.TransformVectorNoScale(Gun->Bore).GetSafeNormal();
	bOutNear = Ship->FineForm == ShipFineCore::Form::Near;
	return OutWorld.Num() > 0;
}

// ---------------------------------------------------------------------------------------------------------------
// The open sea of a fleet action (ASeaBattle): no land, and its ships under way.

bool AAirStage::RaiseSea(const FVector2D& Middle, double InSunAzimuth, double InSunElevation, double InUnitsPerMetre, FBattleEffects* InEffects, uint64 Seed)
{
	// (what an earlier Raise put up is taken down first, as Raise does)
	for (TObjectPtr<UTheaterStillMesh>& Mesh : StillMeshes)
	{
		if (Mesh)
		{
			Mesh->DestroyComponent();
		}
	}
	StillMeshes.Reset();
	for (TObjectPtr<UProceduralMeshComponent>& Mesh : ShipMeshes)
	{
		if (Mesh)
		{
			Mesh->DestroyComponent();
		}
	}
	ShipMeshes.Reset();
	DropGunPieces();
	Ships.Reset();
	if (Crews.IsValid())
	{
		Crews->Clear();
	}
	OilLit.Reset();
	// (the battle's own run of looks: the same action played again looks the same)
	Looks.Begin(Seed ^ 0x5EAu);
	StageKey = TEXT("sea");
	StageAim = Middle;
	StageTurn = 0.0;
	BoardTarget = Middle;
	UnitsPerMetre = FMath::Max(InUnitsPerMetre, 0.001);
	Effects = InEffects;
	Palette.Reset();
	PaletteNames.Reset();
	Parts.Reset();
	Tanks.Reset();
	Hangars.Reset();
	Palms.Reset();
	Yard.Reset();
	TestBook.Reset();
	GridCols = GridRows = 0;
	GridZ.Reset();
	SunAzimuth = InSunAzimuth;
	SunElevation = FMath::Clamp(InSunElevation, 2.0, 89.0);
	UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_MapSurface.M_MapSurface"));
	if (!Surface)
	{
		UE_LOG(LogTheater, Warning, TEXT("Stage: M_MapSurface is missing (Tools/build_content.py makes it); the default material stands in."));
		Surface = UMaterial::GetDefaultMaterial(MD_Surface);
	}
	// (without the campaign map's own parts, the same to see: Battle/FieldPaint.h)
	UMaterialInterface* Plain = FieldPaint::Surface(Surface);
	UMaterialInterface* Steel = FieldPaint::Steel(Surface);
	auto Ink = [this](UMaterialInterface* On, float Roughness, float Specular)
	{
		UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(On, this);
		Made->SetScalarParameterValue(TEXT("Roughness"), Roughness);
		Made->SetScalarParameterValue(TEXT("Specular"), Specular);
		Made->SetScalarParameterValue(TEXT("Grain"), 0.0f);
		Made->SetScalarParameterValue(TEXT("Tooth"), 0.0f);
		return Made;
	};
	// (the sea and the ships' steel as Raise makes them; there is no ground to ink)
	SeaInk = Ink(Plain, 0.2f, 0.5f);
	SteelInk = Ink(Steel, 0.55f, 0.4f);
	// THE MOVING SEA for the fleet action (Brian, 21 November 23:37Z: "make the water more realistic"): Pearl's moving
	// sea, with the battle's own wind (SetSeaWind), seen from the fleet camera's low eye, 28 to 60 m up with the ships
	// 1 to 3 km off (the art director's fleet water targets, 23:44Z): the sea mirrors the sky looked at low across it,
	// so it lightens to nearly the sky's own colour at the horizon (0.8 to 0.9 of it), to 0.55 to 0.7 of it where the
	// ships are, and keeps its blue-grey near; the waves' detail folds into a smooth mirror by about 5 km, and the open
	// sea's long patches tilt it a degree or so, not five (which a low eye squeezed into stripes 40 levels deep). Without
	// the material, or with -TheaterFlatSea, the still sea as before. "-TheaterSeaReflect=" scales how much of the sky
	// the sea mirrors (1 as set; 0 none), "-TheaterSeaHigh=" the sky higher up that near water mirrors (1 as set),
	// "-TheaterSeaHaze=" how far the horizon lifts toward the sky (0.6 of it), "-TheaterSeaTint=r,g,b" its paint.
	if (UMaterialInstanceDynamic* Moving = MovingSea(false))
	{
		SeaInk = Moving;
		float Reflect = 1.0f;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaReflect="), Reflect);
		// (the sky's light at the horizon, as the engine takes it: SetSeaWind's, or the Mac's first sea frames' sky, a
		// still's 229, 230, 231 through the battle's grade undone; and higher up a fifth of it and bluer, as those frames
		// show the sky 13 degrees up; "-TheaterSeaHigh=" scales that)
		const FLinearColor Sky = SeaSky.A > 0.0f ? SeaSky : FLinearColor(0.57f, 0.62f, 0.71f);
		float Upper = 1.0f, Haze = 0.6f;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaHigh="), Upper);
		FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaHaze="), Haze);
		Upper = FMath::Max(Upper, 0.0f);
		Moving->SetScalarParameterValue(TEXT("SkyReflect"), FMath::Max(Reflect, 0.0f));
		Moving->SetVectorParameterValue(TEXT("SkyColour"), FLinearColor(Sky.R, Sky.G, Sky.B, 1.0f));
		Moving->SetVectorParameterValue(TEXT("SkyHigh"), FLinearColor(Sky.R * 0.17f * Upper, Sky.G * 0.20f * Upper, Sky.B * 0.23f * Upper, 1.0f));
		// (the facets a low eye sees lean toward it by 3 degrees and four tenths of the wind's slopes, Cox and Munk's
		// mean square 0.003 + 0.00512 U, less a tenth of how low it looks: fitted to a rough sea's mirror worked out over
		// its slopes; the sky falls off over 6 degrees up)
		const double Slopes = FMath::Atan(FMath::Sqrt(0.003 + 0.00512 * FMath::Clamp(SeaWind, 2.0, 14.0)));
		Moving->SetScalarParameterValue(TEXT("SkyTilt"), static_cast<float>(FMath::DegreesToRadians(3.0) + 0.4 * Slopes));
		Moving->SetScalarParameterValue(TEXT("SkyTiltFall"), 0.1f);
		Moving->SetScalarParameterValue(TEXT("SkyBend"), static_cast<float>(FMath::DegreesToRadians(6.0)));
		const double WorldPerMetre = UnitsPerMetre * FMath::Max(GetActorScale3D().X, 0.0001);
		// (the air between: half way to "-TheaterSeaHaze=" of the sky's colour, 0.6, at 5 km)
		Moving->SetScalarParameterValue(TEXT("HazeReach"), static_cast<float>(5000.0 * WorldPerMetre));
		Moving->SetScalarParameterValue(TEXT("HazeTop"), FMath::Clamp(Haze, 0.0f, 1.5f));
		// (the whitecaps' tails faint on the darker sea: the water +15 to +40 at first, the art director's targets)
		Moving->SetScalarParameterValue(TEXT("TailShare"), 0.4f);
		Moving->SetScalarParameterValue(TEXT("FarDepth"), static_cast<float>(3500.0 * WorldPerMetre));
		Moving->SetScalarParameterValue(TEXT("FarLean"), 0.2f);
		// (the whitecaps out to 1.6 km in a light breeze and 3.4 km in a strong one, gone 2.5 km further)
		const double Caps = 1000.0 + 800.0 * FMath::Clamp(0.8 + (SeaWind - 4.4) * (2.2 / 7.9), 0.8, 3.0);
		Moving->SetScalarParameterValue(TEXT("FoamFadeFrom"), static_cast<float>(Caps * WorldPerMetre));
		Moving->SetScalarParameterValue(TEXT("FoamFadeSpan"), static_cast<float>(2500.0 * WorldPerMetre));
		// (and near the eye faded, to 0.3 of themselves within 30 m, wholly back 60 m beyond: close up their picture
		// showed as flat white patches with hard edges, the art director on the Mac's Samar frames of 22 November;
		// "-TheaterSeaNearCaps=from,span,keep" in metres and a share tries others)
		{
			double NearFrom = 30.0, NearSpan = 60.0, NearKeep = 0.3;
			FString NearAsked;
			TArray<FString> NearBits;
			if (FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaNearCaps="), NearAsked, false) && NearAsked.ParseIntoArray(NearBits, TEXT(","), false) >= 1)
			{
				double* const Kept[3] = { &NearFrom, &NearSpan, &NearKeep };
				for (int32 K = 0; K < 3 && K < NearBits.Num(); ++K)
				{
					if (!NearBits[K].TrimStartAndEnd().IsEmpty())
					{
						*Kept[K] = FCString::Atod(*NearBits[K]);
					}
				}
			}
			Moving->SetScalarParameterValue(TEXT("CapNearFrom"), static_cast<float>(FMath::Max(NearFrom, 0.0) * WorldPerMetre));
			Moving->SetScalarParameterValue(TEXT("CapNearSpan"), static_cast<float>(FMath::Max(NearSpan, 1.0) * WorldPerMetre));
			Moving->SetScalarParameterValue(TEXT("CapNearKeep"), static_cast<float>(FMath::Clamp(NearKeep, 0.0, 1.0)));
		}
		// (the near water a deep blue-grey, blue over red by 20 to 35 and green over red by 10 to 20 after the battle's
		// grade, not teal: the paint a little bluer than Pearl's; under a grade of other gains than the battle grade's
		// 1.08 and 0.87 its red and blue are put back by a little more than the gains' change, as the sky it mirrors is
		// not: under the sea's neutral grade, 1.0 and 0.97, the near water's blue over red 30 to 34 against 38 to 40
		// left alone, worked out on the fitted curve)
		const double TintRed = FMath::Pow(1.08 / SeaGrade.X, 1.24), TintBlue = FMath::Pow(0.87 / SeaGrade.Y, 1.5);
		FLinearColor Tint(static_cast<float>(0.92 * TintRed), 0.95f, static_cast<float>(1.12 * TintBlue));
		FString Asked;
		if (FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaTint="), Asked, false))
		{
			TArray<FString> Bits;
			Asked.ParseIntoArray(Bits, TEXT(","));
			if (Bits.Num() == 3)
			{
				Tint = FLinearColor(FCString::Atof(*Bits[0]), FCString::Atof(*Bits[1]), FCString::Atof(*Bits[2]));
			}
		}
		Moving->SetVectorParameterValue(TEXT("Tint"), Tint);
		SeaPatchTilt = 15.0;
	}
	BuildSea();
	bRaised = true;
	UE_LOG(LogTheater, Display, TEXT("Stage: the open sea raised round (%.0f, %.0f), the sun at %.0f degrees, %.0f up."), Middle.X, Middle.Y, SunAzimuth, SunElevation);
	return true;
}

void AAirStage::SetSeaWind(double Downwind, double Speed, const FLinearColor& SkyAtHorizon, const FVector2D& GradeRedBlue)
{
	SeaDownwind = FMath::RadiansToDegrees(Downwind);
	SeaWind = FMath::Max(Speed, 0.0);
	SeaSky = FLinearColor(SkyAtHorizon.R, SkyAtHorizon.G, SkyAtHorizon.B, 1.0f);
	SeaGrade = FVector2D(FMath::Clamp(GradeRedBlue.X, 0.5, 1.5), FMath::Clamp(GradeRedBlue.Y, 0.5, 1.5));
}

void AAirStage::TearCaps(UTexture2D* Lace)
{
	// (a sea made before this has no "LaceUnits": its near whitecaps stay faded, as RaiseSea set them)
	if (!SeaInk || !Lace || SeaInk->K2_GetScalarParameterValue(TEXT("LaceUnits")) <= 0.0f)
	{
		UE_LOG(LogTheater, Warning, TEXT("Stage: the whitecaps near the eye stay as they were (M_StageSea was made before the row seafoam: TC_REBUILD=M_StageSea)."));
		return;
	}
	bSeaInkTold = true;
	SeaInk->SetTextureParameterValue(TEXT("Lace"), Lace);
	SeaInk->SetScalarParameterValue(TEXT("LaceUnits"), static_cast<float>(UnitsPerMetre * FMath::Max(GetActorScale3D().X, 0.0001)));
	SeaInk->SetScalarParameterValue(TEXT("CapLace"), 1.0f);
	SeaInk->SetScalarParameterValue(TEXT("CapNearKeep"), 1.0f);
}

void AAirStage::RoughCaps()
{
	if (!SeaInk || SeaInk->K2_GetScalarParameterValue(TEXT("LaceUnits")) <= 0.0f)
	{
		return; // (as TearCaps says)
	}
	if (!SeaRough)
	{
		const std::vector<uint8_t> Rough = SeaCaps::Make(SeaCaps::Side, 160.0);
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(SeaCaps::Side * SeaCaps::Side);
		for (int32 K = 0; K < Pixels.Num(); ++K)
		{
			Pixels[K] = FColor(Rough[K * 4], Rough[K * 4 + 1], Rough[K * 4 + 2], Rough[K * 4 + 3]);
		}
		SeaRough = CampaignTextures::Create(SeaCaps::Side, SeaCaps::Side, Pixels, false, true, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("StageSeaRough")));
	}
	const double WorldPerMetre = UnitsPerMetre * FMath::Max(GetActorScale3D().X, 0.0001);
	bSeaInkTold = true;
	SeaInk->SetTextureParameterValue(TEXT("Foam"), SeaRough);
	SeaInk->SetScalarParameterValue(TEXT("CapLace"), static_cast<float>(SeaCaps::Lace));
	SeaInk->SetScalarParameterValue(TEXT("CapCrisp"), static_cast<float>(SeaCaps::Crisp)); // (a sea made before this has none: as they were)
	SeaInk->SetScalarParameterValue(TEXT("FoamNear"), static_cast<float>(SeaCaps::Near * WorldPerMetre));
	SeaInk->SetScalarParameterValue(TEXT("FoamSpan"), static_cast<float>(SeaCaps::Span * WorldPerMetre));
	SeaInk->SetScalarParameterValue(TEXT("FarCount"), static_cast<float>(SeaCaps::Left));
	SeaInk->SetScalarParameterValue(TEXT("FarShare"), static_cast<float>(SeaCaps::Speck));
	UE_LOG(LogTheater, Display, TEXT("Stage: the breaking waves torn from the first (Battle/SeaCaps.h; -TheaterSeaOldCaps: as before)."));
}

bool AAirStage::SameWaves(UMaterialInstanceDynamic* To) const
{
	if (!To || !SeaInk || !SeaRipples)
	{
		return false;
	}
	To->SetTextureParameterValue(TEXT("Ripples"), SeaRipples);
	for (const TCHAR* Name : { TEXT("SwellA"), TEXT("SwellB"), TEXT("ChopA"), TEXT("ChopB"), TEXT("RippleA"), TEXT("RippleB"), TEXT("SkyColour"), TEXT("SkyHigh") })
	{
		To->SetVectorParameterValue(Name, SeaInk->K2_GetVectorParameterValue(Name));
	}
	for (const TCHAR* Name : { TEXT("SkyTilt"), TEXT("SkyTiltFall"), TEXT("SkyBend"), TEXT("FarDepth"), TEXT("FarLean") })
	{
		To->SetScalarParameterValue(Name, SeaInk->K2_GetScalarParameterValue(Name));
	}
	return true;
}

UTexture2D* AAirStage::LaceOfSea()
{
	if (!SeaLace)
	{
		static constexpr int32 Side = 512;
		std::vector<uint8_t> Lace;
		FleetSwell::MakeLace(Side, Lace);
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(Side * Side);
		for (int32 K = 0; K < Pixels.Num(); ++K)
		{
			Pixels[K] = FColor(Lace[K * 4], Lace[K * 4 + 1], Lace[K * 4 + 2], Lace[K * 4 + 3]);
		}
		SeaLace = CampaignTextures::Create(Side, Side, Pixels, false, true, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("StageSeaLace")));
	}
	return SeaLace;
}

void AAirStage::AirWaves(bool bBreakers)
{
	const FLinearColor ReadA = SeaInk ? SeaInk->K2_GetVectorParameterValue(TEXT("FoamA")) : FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);
	const FLinearColor ReadB = SeaInk ? SeaInk->K2_GetVectorParameterValue(TEXT("FoamB")) : ReadA;
	if (ReadA.A <= 0.0f || ReadB.A <= 0.0f || (ReadA.R == 0.0f && ReadA.G == 0.0f))
	{
		return; // (a still sea, or the plain sheet drawn where M_StageSea is missing: no whitecaps on it)
	}
	// (a read's way and how much of the picture goes to the world's unit, and how much of it slides by in a second: a picture
	// so many times as large gives up that much of each)
	auto Sized = [](const FLinearColor& Read, double Times)
	{
		const float By = static_cast<float>(1.0 / Times);
		return FLinearColor(Read.R * By, Read.G * By, Read.B * By, Read.A);
	};
	bSeaInkTold = true;
	SeaInk->SetVectorParameterValue(TEXT("FoamA"), Sized(ReadA, bBreakers ? AirCaps::BreakersSmall : AirCaps::Small));
	SeaInk->SetVectorParameterValue(TEXT("FoamB"), Sized(ReadB, bBreakers ? AirCaps::BreakersLarge : AirCaps::Large));
	const double WorldPerMetre = UnitsPerMetre * FMath::Max(GetActorScale3D().X, 0.0001);
	SeaInk->SetScalarParameterValue(TEXT("FoamNear"), static_cast<float>(AirCaps::Near * WorldPerMetre));
	SeaInk->SetScalarParameterValue(TEXT("FoamSpan"), static_cast<float>(AirCaps::Span * WorldPerMetre));
	SeaInk->SetScalarParameterValue(TEXT("FarCount"), static_cast<float>(AirCaps::Left));
	SeaInk->SetScalarParameterValue(TEXT("FarShare"), static_cast<float>(AirCaps::Speck));
	SeaInk->SetScalarParameterValue(TEXT("HeadFade"), static_cast<float>(AirCaps::Dulls));
	SeaInk->SetScalarParameterValue(TEXT("TailLife"), static_cast<float>(AirCaps::Foam));
	const bool bTears = SeaInk->K2_GetScalarParameterValue(TEXT("LaceUnits")) > 0.0f;
	if (bTears)
	{
		TearCaps(LaceOfSea());
	}
	if (!bBreakers)
	{
		SeaInk->SetScalarParameterValue(TEXT("CapShare"), static_cast<float>(bTears ? AirCaps::Share : AirCaps::ShareWhole));
		SeaInk->SetScalarParameterValue(TEXT("TailShare"), static_cast<float>(bTears ? 1.0 : AirCaps::FoamWhole));
		UE_LOG(LogTheater, Display, TEXT("Stage: the breaking waves of many sizes, for an eye in the air (AIR-SCENE.md item 159; -TheaterAirOldCaps: as before), %s."),
			bTears ? TEXT("torn into foam") : TEXT("whole: M_StageSea was made before it could tear them (TC_REBUILD=M_StageSea)"));
		return;
	}
	// (item 178: each a crest that topples, with its foam behind it, painted as it is; the picture the material reads is another,
	// the material the same)
	if (!SeaBreakers)
	{
		const double Began = FPlatformTime::Seconds();
		const std::vector<uint8_t> Painted = AirBreakers::Paint(AirCaps::BreakersSide, AirCaps::BreakersMetres, AirCaps::Breakers);
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(AirCaps::BreakersSide * AirCaps::BreakersSide);
		for (int32 K = 0; K < Pixels.Num(); ++K)
		{
			Pixels[K] = FColor(Painted[K * 4], Painted[K * 4 + 1], Painted[K * 4 + 2], Painted[K * 4 + 3]);
		}
		SeaBreakers = CampaignTextures::Create(AirCaps::BreakersSide, AirCaps::BreakersSide, Pixels, false, true, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("StageSeaBreakers")));
		UE_LOG(LogTheater, Display, TEXT("Stage: the breaking waves' own picture painted in %.0f ms."), 1000.0 * (FPlatformTime::Seconds() - Began));
	}
	SeaInk->SetTextureParameterValue(TEXT("Foam"), SeaBreakers);
	SeaInk->SetScalarParameterValue(TEXT("CapLace"), static_cast<float>(bTears ? AirCaps::BreakersLace : 0.0));
	SeaInk->SetScalarParameterValue(TEXT("CapShare"), static_cast<float>(AirCaps::BreakersShare));
	SeaInk->SetScalarParameterValue(TEXT("TailShare"), 1.0f);
	SeaInk->SetVectorParameterValue(TEXT("HeadColour"), FLinearColor(AirCaps::Crest[0], AirCaps::Crest[1], AirCaps::Crest[2], 1.0f));
	SeaInk->SetVectorParameterValue(TEXT("TailColour"), FLinearColor(AirCaps::Stain[0], AirCaps::Stain[1], AirCaps::Stain[2], 1.0f));
	UE_LOG(LogTheater, Display, TEXT("Stage: each breaking wave a crest with its foam behind it (AIR-SCENE.md item 178; -TheaterAirCutCaps: as torn chips, before)."));
}

void AAirStage::AirShine()
{
	const FLinearColor Fine = SeaInk ? SeaInk->K2_GetVectorParameterValue(TEXT("RippleA")) : FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);
	if (Fine.A <= 0.0f || (Fine.R == 0.0f && Fine.G == 0.0f))
	{
		return; // (a still sea, or the plain sheet drawn where M_StageSea is missing: nothing on it leans)
	}
	bSeaInkTold = true;
	// (a read's last number is how much it leans the water)
	auto Leans = [this](const TCHAR* Name, double Times)
	{
		FLinearColor Read = SeaInk->K2_GetVectorParameterValue(Name);
		Read.A *= static_cast<float>(Times);
		SeaInk->SetVectorParameterValue(Name, Read);
	};
	Leans(TEXT("ChopA"), AirShine::Chop);
	Leans(TEXT("ChopB"), AirShine::Chop);
	Leans(TEXT("RippleA"), AirShine::Ripples);
	Leans(TEXT("RippleB"), AirShine::Ripples);
	const double WorldPerMetre = UnitsPerMetre * FMath::Max(GetActorScale3D().X, 0.0001);
	SeaInk->SetScalarParameterValue(TEXT("Roughness"), static_cast<float>(AirShine::Rough));
	SeaInk->SetScalarParameterValue(TEXT("RoughFar"), static_cast<float>(AirShine::RoughFar));
	SeaInk->SetScalarParameterValue(TEXT("FarDepth"), static_cast<float>(AirShine::Far * WorldPerMetre));
	SeaInk->SetScalarParameterValue(TEXT("FarLean"), static_cast<float>(AirShine::FarLean));
	SeaInk->SetScalarParameterValue(TEXT("SlickRough"), static_cast<float>(AirShine::Slick));
	SeaInk->SetScalarParameterValue(TEXT("GustRough"), static_cast<float>(AirShine::Gust));
	SeaInk->SetScalarParameterValue(TEXT("SlickSpecular"), static_cast<float>(AirShine::SlickGives));
	SeaInk->SetScalarParameterValue(TEXT("GustSpecular"), static_cast<float>(AirShine::GustGives));
	UE_LOG(LogTheater, Display, TEXT("Stage: the sun on the sea in fine sparkle, for an eye in the air (AIR-SCENE.md item 167; -TheaterAirOldShine: as before)."));
}

void AAirStage::Steer(int32 Id, const FVector2D& At, double Face, double Heel, double Pitch, double Heave)
{
	FShip* Ship = Ships.Find(Id);
	if (!Ship || Ship->bGone)
	{
		return;
	}
	Ship->bUnderWay = true;
	Ship->Given.At = At;
	Ship->Given.Face = Face;
	const double SeaZ = Ship->Base.Z;
	Ship->Base = BoardToLocal(At, 0.0);
	Ship->Base.Z = SeaZ;
	// (a model is built with its bow toward -X: turned half round more, the bow lies along her heading)
	Ship->Yaw = HeadingToYaw(Face) + 180.0;
	// (turned so, her model's +Y is her port side: a list plus, which lowers it, is a heel to port; a trim plus is down
	// by the bow)
	Ship->WayList = -Heel;
	Ship->WayTrim = -Pitch;
	Ship->WayHeave = Heave;
}

void AAirStage::SetShown(int32 Id, bool bShown)
{
	FShip* Ship = Ships.Find(Id);
	// (only as it changes; a ship gone under stays as her end left her)
	if (!Ship || Ship->bGone || Ship->bHidden == !bShown)
	{
		return;
	}
	Ship->bHidden = !bShown;
	if (Ship->Hull)
	{
		Ship->Hull->SetVisibility(bShown);
	}
	if (Ship->Fore)
	{
		Ship->Fore->SetVisibility(bShown);
	}
	// (her guns drawn on their own go with her: a hull's visibility is its own)
	for (FShip::FGun& Gun : Ship->Guns)
	{
		if (Gun.Mount)
		{
			Gun.Mount->SetVisibility(bShown);
		}
		if (Gun.Barrel)
		{
			Gun.Barrel->SetVisibility(bShown);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// The stage test: "-TheaterStage=oahu" (or "midway", "midway-fleet"), "-TheaterStageShots=<folder>".

bool AAirStage::WantsTest(FString& OutKey)
{
	return FParse::Value(FCommandLine::Get(), TEXT("TheaterStage="), OutKey) && !OutKey.IsEmpty();
}

void AAirStage::BeginTest(const FString& Key)
{
	// (begun two seconds in, once the table and the hour's light are up, so that they are put away after)
	PendingTest = Key;
	SetActorTickEnabled(true);
}

void AAirStage::StartTest(const FString& Key)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const bool bFleet = Key == TEXT("midway-fleet");
	const FString Stage = bFleet ? FString(TEXT("midway")) : Key;
	FVector2D Aim = FVector2D::ZeroVector;
	if (!Raise(Stage, Aim, 0.0, FVector2D::ZeroVector, 100.0, nullptr))
	{
		QuitTest(FString::Printf(TEXT("the stage %s could not be raised (is Content/Data/Stages/%s.json staged with the build?)"), *Stage, *Stage));
		return;
	}
	if (bFleet && TestBook.IsValid())
	{
		// (off Midway the strike is on the Kido Butai at sea: the board is centred on its box)
		const TArray<double> At = StageParts::Numbers(TestBook->TryGetField(TEXT("aim")));
		if (At.Num() == 2)
		{
			StageAim = FVector2D(At[0], At[1]);
			for (TObjectPtr<UTheaterStillMesh>& Mesh : StillMeshes)
			{
				Mesh->DestroyComponent();
			}
			StillMeshes.Reset();
			BuildSea();
			BuildGround();
			BuildWorks();
		}
	}
	StageKey = Key;
	OwnEffects = MakeUnique<FBattleEffects>();
	if (OwnEffects->Begin(Root, UnitsPerMetre, [this](const FVector& Point) { return FVector(Point.X, Point.Y, GroundZ(Point)); }))
	{
		Effects = OwnEffects.Get();
		Effects->SetGroundShared(true); // (tc.Speed.PuffsCores: GroundZ only reads)
		Effects->SetLampShine(0.0f);
		Effects->SetSun(TowardSun());
		Effects->SetWind(FVector(-2.0, 3.0, 0.0)); // (the trade wind, from the north-east)
	}
	// The record's ships, numbered from 1 in the file's order (Pearl Harbor's berths; the Kido Butai's box).
	if (Key != TEXT("midway") && TestBook.IsValid())
	{
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (TestBook->TryGetArrayField(TEXT("ships"), List))
		{
			TArray<FStageShip> Given;
			for (int32 K = 0; K < List->Num(); ++K)
			{
				const TSharedPtr<FJsonObject>* Item = nullptr;
				if (!(*List)[K]->TryGetObject(Item))
				{
					continue;
				}
				FStageShip& Ship = Given.AddDefaulted_GetRef();
				Ship.Id = K + 1;
				(*Item)->TryGetStringField(TEXT("cls"), Ship.Class);
				(*Item)->TryGetStringField(TEXT("nat"), Ship.Nation);
				(*Item)->TryGetStringField(TEXT("name"), Ship.Name);
				(*Item)->TryGetBoolField(TEXT("dock"), Ship.bDock);
				const TArray<double> At = StageParts::Numbers((*Item)->TryGetField(TEXT("at")));
				double Face = 0.0;
				(*Item)->TryGetNumberField(TEXT("face"), Face);
				if (At.Num() == 2)
				{
					Ship.At = StageToBoard(FVector2D(At[0], At[1]));
				}
				Ship.Face = FMath::DegreesToRadians(Face) - StageTurn;
			}
			SetShips(Given);
		}
	}
	// The table and its armies are put out of sight; the light and the air are the hour's at the stage.
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->IsA<ACampaignMapActor>() || It->IsA<AArmyPiece>())
		{
			It->SetActorHiddenInGame(true);
		}
		if (ACampaignEnvironment* Environment = Cast<ACampaignEnvironment>(*It))
		{
			Environment->SetActorTickEnabled(false);
			double Density = 0.0006, Falloff = 0.005;
			FString Asked;
			TArray<FString> Bits;
			// ("-TheaterStageFog=density,falloff" tries other air)
			if (FParse::Value(FCommandLine::Get(), TEXT("TheaterStageFog="), Asked, false) && Asked.ParseIntoArray(Bits, TEXT(",")) == 2)
			{
				Density = FCString::Atod(*Bits[0]);
				Falloff = FCString::Atod(*Bits[1]);
			}
			TArray<UExponentialHeightFogComponent*> Fogs;
			Environment->GetComponents(Fogs);
			for (UExponentialHeightFogComponent* Fog : Fogs)
			{
				Fog->SetStartDistance(0.0f);
				Fog->SetFogDensity(static_cast<float>(Density));
				Fog->SetFogHeightFalloff(static_cast<float>(Falloff));
				Fog->SetFogMaxOpacity(0.85f);
				Fog->SetFogInscatteringColor(FLinearColor(0.55f, 0.66f, 0.78f));
			}
			TArray<UDirectionalLightComponent*> Lights;
			Environment->GetComponents(Lights);
			UDirectionalLightComponent* Brightest = nullptr;
			for (UDirectionalLightComponent* Light : Lights)
			{
				if (!Brightest || Light->Intensity > Brightest->Intensity)
				{
					Brightest = Light;
				}
			}
			if (Brightest)
			{
				Brightest->SetWorldRotation((-TowardSun()).Rotation());
			}
		}
	}
	TestCamera = World->SpawnActor<ACameraActor>();
	if (TestCamera)
	{
		// (the whole window, whatever its shape: the first pictures had black bars above and below)
		TestCamera->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	if (APlayerController* Controller = World->GetFirstPlayerController())
	{
		if (TestCamera)
		{
			Controller->SetViewTarget(TestCamera);
		}
		if (Controller->GetHUD())
		{
			Controller->GetHUD()->bShowHUD = false;
		}
	}
	FParse::Value(FCommandLine::Get(), TEXT("TheaterStageShots="), TestFolder);
	if (!TestCamera)
	{
		QuitTest(TEXT("the test camera did not spawn"));
		return;
	}
	if (!TestFolder.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*TestFolder, true);
	}
	TestPlan();
	bTest = true;
	TestStart = World->GetTimeSeconds();
	SetActorTickEnabled(true);
	const FString Where = TestFolder.IsEmpty() ? FString(TEXT(" (no folder: watch it)")) : TEXT(" into ") + TestFolder;
	UE_LOG(LogTheater, Display, TEXT("Stage test: %s, %d ships, %d pictures%s."), *Key, Ships.Num(), TestShots.Num(), *Where);
}

void AAirStage::TestPlan()
{
	TestShots.Reset();
	TestBeats.Reset();
	auto IdOf = [this](const TCHAR* Name) -> int32
	{
		for (const TPair<int32, FShip>& Pair : Ships)
		{
			if (Pair.Value.Given.Name == Name)
			{
				return Pair.Key;
			}
		}
		return 0;
	};
	auto Shot = [this](const TCHAR* Name, double At, const FVector& Eye, const FVector& Look, double Lens)
	{
		TestShots.Add({ Name, At, Eye, Look, Lens });
	};
	auto Beat = [this](double At, int32 Ship, const TCHAR* What, const TCHAR* How, bool bBig = false)
	{
		if (Ship > 0)
		{
			TestBeats.Add({ At, Ship, What, How, bBig });
		}
	};
	if (FParse::Param(FCommandLine::Get(), TEXT("TheaterStageReel")) && Looks.IsReady())
	{
		// The looks reel: each look a ship can show when she survives a hit, one after another on a ship the test keeps
		// afloat, two pictures each (the burst, then what follows), so the art director sees every one (the pre-check,
		// 20 November 15:19Z: in the battles themselves nearly every recorded hit comes with the ship's end).
		// (Nevada, a battleship in harbour; Hiryu, a carrier at sea, for the deck park and the hangar)
		int32 Order = 0;
		if (const FShip* Ship = Ships.Find(IdOf(StageKey == TEXT("oahu") ? TEXT("Nevada") : TEXT("Hiryu"))))
		{
			const FVector2D Stage = BoardToStage(Ship->Given.At);
			const double Reach = FMath::Max(Ship->Long * 1.6, 160.0);
			const FVector Her(Stage.X, Stage.Y, 6.0), Eye(Stage.X - Reach * 0.8, Stage.Y - Reach * 0.6, FMath::Max(Ship->High * 1.4, 24.0));
			for (const FString& Look : Looks.ReelOf(Ship->Given.Class, Ship->bHarbour))
			{
				const double At = 4.0 + Order * 44.0;
				TestBeats.Add({ At, Ship->Given.Id, TEXT("look"), Look, false });
				const FString Key = Look.Left(Look.Find(TEXT("|"))).Replace(TEXT("ship."), TEXT(""));
				TestShots.Add({ FString::Printf(TEXT("reel-%02d-%s-a"), Order + 1, *Key), At + 1.5, Eye, Her, 40.0 });
				TestShots.Add({ FString::Printf(TEXT("reel-%02d-%s-b"), Order + 1, *Key), At + 40.0, Eye, Her, 40.0 });
				++Order;
			}
		}
		UE_LOG(LogTheater, Display, TEXT("Stage test: the looks reel, %d looks."), Order);
		return;
	}
	if (StageKey == TEXT("oahu"))
	{
		// 7 December 1941, Battleship Row (the origin is berth F-6, the row runs south-west to north-east).
		Beat(4.0, IdOf(TEXT("West Virginia")), TEXT("hit"), TEXT("torpedo"));
		Beat(4.5, IdOf(TEXT("Oklahoma")), TEXT("hit"), TEXT("torpedo"));
		Beat(5.0, IdOf(TEXT("California")), TEXT("hit"), TEXT("torpedo"));
		Beat(6.0, IdOf(TEXT("Oklahoma")), TEXT("sink"), TEXT("capsize"));
		Beat(9.0, IdOf(TEXT("Arizona")), TEXT("hit"), TEXT("level"));
		Beat(9.3, IdOf(TEXT("Arizona")), TEXT("sink"), TEXT("explode"), true);
		Beat(12.0, IdOf(TEXT("West Virginia")), TEXT("sink"), TEXT("settle"));
		Beat(14.0, IdOf(TEXT("California")), TEXT("sink"), TEXT("settle"));
		Beat(16.0, IdOf(TEXT("Nevada")), TEXT("hit"), TEXT("dive"));
		Beat(18.0, IdOf(TEXT("Shaw")), TEXT("sink"), TEXT("explode"));
		Beat(20.0, IdOf(TEXT("Cassin")), TEXT("sink"), TEXT("capsize"));
		Beat(20.5, IdOf(TEXT("Downes")), TEXT("sink"), TEXT("burn"));
		Shot(TEXT("01-approach"), 3.0, FVector(-9000, 26000, 3200), FVector(-1000, 0, 0), 45);
		Shot(TEXT("02-torpedo-run"), 5.2, FVector(1100, -900, 18), FVector(0, 0, 8), 40);
		Shot(TEXT("03-arizona"), 9.9, FVector(700, -350, 60), FVector(181, 115, 30), 45);
		Shot(TEXT("04-row-from-ford-island"), 26.0, FVector(-230, 260, 14), FVector(300, -120, 12), 50);
		Shot(TEXT("05-dive-view"), 30.0, FVector(-600, -2200, 3300), FVector(0, 0, 0), 35);
		Shot(TEXT("06-aftermath"), 70.0, FVector(1500, -1500, 120), FVector(0, 0, 10), 40);
	}
	else if (StageKey == TEXT("midway-fleet"))
	{
		// 4 June 1942, the Kido Butai in its box (stage metres: the box is round the aim).
		const FVector A(StageAim.X, StageAim.Y, 0.0);
		Beat(4.0, IdOf(TEXT("Kaga")), TEXT("hit"), TEXT("dive"));
		Beat(4.3, IdOf(TEXT("Kaga")), TEXT("hit"), TEXT("dive"));
		Beat(4.6, IdOf(TEXT("Kaga")), TEXT("hit"), TEXT("dive"));
		Beat(5.0, IdOf(TEXT("Akagi")), TEXT("hit"), TEXT("dive"));
		Beat(5.2, IdOf(TEXT("Soryu")), TEXT("hit"), TEXT("dive"));
		Beat(5.5, IdOf(TEXT("Soryu")), TEXT("hit"), TEXT("dive"));
		Beat(6.0, IdOf(TEXT("Kaga")), TEXT("sink"), TEXT("burn"));
		Beat(7.0, IdOf(TEXT("Soryu")), TEXT("sink"), TEXT("burn"));
		Beat(8.0, IdOf(TEXT("Akagi")), TEXT("sink"), TEXT("burn"));
		Beat(12.0, IdOf(TEXT("Hiryu")), TEXT("hit"), TEXT("dive"));
		Beat(12.5, IdOf(TEXT("Hiryu")), TEXT("sink"), TEXT("explode"), true);
		// (a destroyer of the screen breaking in two, to see it)
		const int32 Screen = Ships.Num() > 0 ? Ships.Num() : 0;
		Beat(14.0, Screen, TEXT("sink"), TEXT("break"));
		Shot(TEXT("01-dive-view"), 3.0, A + FVector(-600, -900, 4200), A, 35);
		Shot(TEXT("02-hits"), 4.8, A + FVector(-1800, -2400, 300), A + FVector(-1250, 1250, 10), 40);
		if (const FShip* Last = Ships.Find(Screen))
		{
			const FVector2D Stage = BoardToStage(Last->Given.At);
			Shot(TEXT("03-break"), 26.0, FVector(Stage.X + 300, Stage.Y - 400, 30), FVector(Stage.X, Stage.Y, 0), 45);
		}
		Shot(TEXT("04-carriers-burning"), 30.0, A + FVector(2500, -3500, 150), A, 40);
		Shot(TEXT("05-far"), 60.0, A + FVector(-9000, -6000, 1500), A, 40);
	}
	else
	{
		// Midway's atoll: the oil tanks on Sand Island and the hangars on Eastern Island bombed and burning.
		Shot(TEXT("01-atoll-approach"), 3.0, FVector(-9000, 8000, 3000), FVector(0, 0, 0), 45);
		Shot(TEXT("02-sand-island-tanks"), 12.0, FVector(-900, -1200, 80), FVector(-1200, -10, 10), 45);
		Shot(TEXT("03-eastern-island"), 14.0, FVector(1200, -600, 60), FVector(2256, 498, 5), 45);
	}
}

void AAirStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!PendingTest.IsEmpty() && GetWorld() && GetWorld()->GetTimeSeconds() > 2.0)
	{
		const FString Key = PendingTest;
		PendingTest.Empty();
		StartTest(Key);
	}
	if (bTest)
	{
		TestTick();
	}
}

void AAirStage::QuitTest(const FString& Why)
{
	// A picture run that cannot go on says why and stops, rather than hang the builder's run.
	UE_LOG(LogTheater, Error, TEXT("Stage test: %s; stopping."), *Why);
	// (only the command line's -TheaterStage starts a test, so there is no game here to keep running)
	bTest = false;
	SetActorTickEnabled(false);
	UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
	FPlatformMisc::RequestExit(false);
}

void AAirStage::TestTick()
{
	UWorld* World = GetWorld();
	if (!World || !TestCamera)
	{
		return;
	}
	const double Now = World->GetTimeSeconds() - TestStart;
	while (NextBeat < TestBeats.Num() && TestBeats[NextBeat].At <= Now)
	{
		const FTestBeat& Beat = TestBeats[NextBeat++];
		if (Beat.What == TEXT("hit"))
		{
			Hit(Beat.Ship, Beat.How, Now);
		}
		else if (Beat.What == TEXT("look"))
		{
			if (const FShip* Ship = Ships.Find(Beat.Ship))
			{
				// Each look alone: the kit cleared of the last look's smoke, fire and steam first (the art director, 20
				// November 17:54Z: from the fourth hit on, each look sat inside the smoke of the ones before it).
				if (Effects)
				{
					Effects->Clear();
					Looks.Cleared();
				}
				Looks.Reel(Beat.Ship, Ship->Given.Class, Beat.How, Ship->bHarbour, Now);
				// And the camera on the look: its first picture close on the hit, from the side it is on and a little
				// toward her nearer end; its second further off on that quarter and lower, where a list, a trim or a lower
				// freeboard shows. (over land, it stands at least 12 m above the ground)
				double Along = 0.0, Up = 0.0, Side = 1.0;
				if (Looks.ReelAim(Beat.Ship, Ship->High, Along, Up, Side))
				{
					const double U = UnitsPerMetre;
					const FRotator Turned(0.0, Ship->Yaw, 0.0);
					const FVector Length = Turned.RotateVector(FVector::ForwardVector), Abeam = Turned.RotateVector(FVector::RightVector);
					const double End = Along < 0.0 ? -1.0 : 1.0; // (her bow's end, minus, or her stern's)
					const double Near = FMath::Max(Ship->Long * 0.55, 70.0), Far = FMath::Max(Ship->Long * 1.1, 130.0);
					const FVector Hit = Ship->Base + Length * (Along * Ship->Long * U) + FVector(0.0, 0.0, Up * U);
					const FVector Middle = Ship->Base + Length * (Along * 0.5 * Ship->Long * U) + FVector(0.0, 0.0, FMath::Min(Ship->High * 0.3, 9.0) * U);
					auto ToStage = [this](const FVector& Local)
					{
						const FVector2D Flat = BoardToStage(FVector2D(Local.Y, Local.X) / UnitsPerMetre);
						return FVector(Flat.X, Flat.Y, Local.Z / UnitsPerMetre);
					};
					auto Above = [this](FVector Stage)
					{
						Stage.Z = FMath::Max(Stage.Z, StageHeight(Stage.X, Stage.Y) + 12.0);
						return Stage;
					};
					const FVector EyeA = Above(ToStage(Hit + (Abeam * (Side * Near) + Length * (End * Near * 0.45)) * U + FVector(0.0, 0.0, FMath::Max(Ship->High * 0.8, 16.0) * U)));
					const FVector EyeB = Above(ToStage(Ship->Base + (Abeam * (Side * Far * 0.7) + Length * (End * Far * 0.75)) * U + FVector(0.0, 0.0, FMath::Max(Ship->High * 0.5, 12.0) * U)));
					for (int32 K = NextShot; K < TestShots.Num() && K < NextShot + 3; ++K)
					{
						FTestShot& Shot = TestShots[K];
						if (Shot.At >= Now && Shot.At <= Now + 43.0 && Shot.Name.StartsWith(TEXT("reel-")))
						{
							const bool bFirst = Shot.Name.EndsWith(TEXT("-a"));
							Shot.Eye = bFirst ? EyeA : EyeB;
							Shot.Look = ToStage(bFirst ? Hit : Middle);
							Shot.Lens = bFirst ? 45.0 : 50.0;
						}
					}
				}
			}
		}
		else
		{
			Sink(Beat.Ship, Beat.How, Beat.bBig, Now);
		}
	}
	if (StageKey == TEXT("midway") && NextBeat == 0 && Now >= 4.0 && Effects)
	{
		// (the atoll has no ships in the test: the bombs fall on its tanks and hangars)
		NextBeat = 1;
		for (const TArray<double>& Tank : Tanks)
		{
			const FVector Spot = StageToWorld(FVector(Tank[0], Tank[1], Tank[2] + Tank[4]));
			Effects->ShellOfSize(Spot, TEXT("bomb250"), TEXT("sand"));
			// (the fuel going up off its roof, as BombOnOil has it in the battle)
			Effects->FuelBall(Spot, static_cast<float>(FMath::Clamp(Tank[3] * 2.0, 15.0, 25.0)));
			Effects->Burn(Spot, static_cast<float>(Tank[3] * 2.0), 1800.0f);
		}
		for (int32 K = 0; K < Hangars.Num(); K += 2)
		{
			const FVector Spot = StageToWorld(FVector(Hangars[K][0], Hangars[K][1], Hangars[K][2]));
			Effects->ShellOfSize(Spot, TEXT("bomb250"), TEXT("sand"));
			Effects->Burn(Spot, 20.0f, 900.0f);
		}
	}
	Advance(Now);
	// The camera stands at the next picture's place from the moment the last one was taken.
	if (NextShot < TestShots.Num())
	{
		const FTestShot& Shot = TestShots[NextShot];
		const FVector Eye = StageToWorld(Shot.Eye), Look = StageToWorld(Shot.Look);
		TestCamera->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		TestCamera->GetCameraComponent()->SetFieldOfView(static_cast<float>(Shot.Lens));
		if (Now >= Shot.At && ShotTakenAt < 0.0)
		{
			if (!TestFolder.IsEmpty())
			{
				FScreenshotRequest::RequestScreenshot(FPaths::Combine(TestFolder, StageKey + TEXT("-") + Shot.Name + TEXT(".png")), false, false);
			}
			UE_LOG(LogTheater, Display, TEXT("Stage test: %s at %.1f s."), *Shot.Name, Now);
			ShotTakenAt = Now;
		}
		else if (ShotTakenAt >= 0.0 && Now >= ShotTakenAt + 0.5)
		{
			// (half a second for the picture to be written before the camera moves on)
			ShotTakenAt = -1.0;
			++NextShot;
		}
	}
	else if (!TestFolder.IsEmpty())
	{
		UE_LOG(LogTheater, Display, TEXT("Stage test: done."));
		bTest = false;
		UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
		FPlatformMisc::RequestExit(false);
	}
	if (Effects)
	{
		int32 Wide = 1600, High = 1000;
		if (APlayerController* Controller = World->GetFirstPlayerController())
		{
			Controller->GetViewportSize(Wide, High);
		}
		Effects->Tick(Now, TestCamera->GetActorLocation(), TestCamera->GetActorRotation(), TestCamera->GetCameraComponent()->FieldOfView, Wide);
	}
}
