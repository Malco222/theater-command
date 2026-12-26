#include "Campaign/CampaignConvoys.h"

#include <vector>

#include "Campaign/ArmyPiece.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignRaids.h"
#include "Campaign/CampaignSeaFights.h"
#include "Campaign/CampaignSounds.h"
#include "Campaign/CampaignView.h"
#include "Campaign/MapArmies.h"
#include "Campaign/MapRaid.h"
#include "Campaign/MapRaidNight.h"
#include "Campaign/TheaterSpeed.h"
#include "Campaign/TheaterStillMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

/*
 * (Release 2, the row trueconvoys: tc.Map.TrueConvoys; Brian, 26 December 2026: "I feel like we have totally skipped the submarine
 * aspect and I want that added to the game".) CONVOYS ON THE SEA LANES, AND THE SUBMARINES THAT HUNT THEM. Campaign/MapConvoy.h says
 * which way a lane's convoys sail, who sails in them, where each is at a moment and how an attack goes, in plain numbers and without
 * Unreal. This lays the ways on the game's own water, makes the ships near the eye, moves them, and draws what is fired.
 *
 *   an open lane    convoys of seven to nine merchantmen with their destroyers, toward the port it feeds;
 *   a raided lane   the same with one more destroyer, and a torpedo now and then in a convoy that is looked at from near by;
 *   a cut lane      nobody.
 *
 * The ships are the sea battles' own with their smallest parts drawn together (four thousand points for a freighter), at half the
 * scale of the player's fleets, which are pieces to be taken hold of and are kept clear of. The merchantmen of a convoy are one mesh
 * that is moved whole. Decoration only: no rule reads any of it, nothing of it is saved, and it cannot be picked up.
 */
namespace
{
	TAutoConsoleVariable<int32> CVarTrueConvoys(
		TEXT("tc.Map.TrueConvoys"), 0,
		TEXT("1: convoys of merchant ships with destroyers sail the campaign map's sea lanes, and on a raided one submarines strike at them. Needs tc.Map.TrueShips and the map's true smoke. 0: dotted lines alone. Seen at once; also -TheaterTrueConvoys."));
	TAutoConsoleVariable<int32> CVarConvoyStrikes(
		TEXT("tc.Map.ConvoyStrikes"), 1,
		TEXT("With tc.Map.TrueConvoys: 1: now and then a convoy on a raided lane is attacked while it is looked at. 2: for a picture or a timing: a convoy is wherever a lane is looked at from near by, and is attacked at once if the lane is raided. 0: none."));
	TAutoConsoleVariable<int32> CVarConvoysMost(
		TEXT("tc.Map.ConvoysMost"), 4,
		TEXT("With tc.Map.TrueConvoys: the most convoys on the water at once, 0 to 8."));

	namespace Convoy = TheaterMapConvoy;
	namespace Shape = TheaterMapRaid;

	constexpr float SeenFrom = 7600.0f;   // from higher up their ships are too small to see
	constexpr float StruckFrom = 5200.0f; // and nobody is attacked who is not seen well
	constexpr double Grows = 1.1;         // seconds for a convoy to come up out of the water, or go
	constexpr double StrikesApart = 50.0; // at least so long from the beginning of one attack to the next
	constexpr double SmokeLasts = 21.0;   // the smoke of a ship that burns, seconds
	constexpr double Cell = 0.9;          // metres: a ship's parts smaller than this are drawn together, a dot of the screen from the lowest height

	const TCHAR* const NameOf[4] = { TEXT("Freighter"), TEXT("Tanker"), TEXT("Troopship"), TEXT("Destroyer") };

	/** A ship with her smallest parts drawn together, metres, her bows toward -X. */
	struct FLeanShip
	{
		FMiniatureMesh Model;
		double Long = 100.0, Beam = 12.0;
	};

	/** One of them, made the first time she is asked for. Null while her file is being read, or where there is none; bOutMade: she was made for this asking, which is enough for one frame. */
	const FLeanShip* LeanShip(const FString& Kind, const FString& Tag, bool* bOutMade = nullptr)
	{
		static TMap<FString, TSharedPtr<FLeanShip>> Kept;
		const FString Key = Kind + TEXT(":") + Tag;
		if (const TSharedPtr<FLeanShip>* Known = Kept.Find(Key))
		{
			return Known->Get();
		}
		TArray<FString> Files;
		FMiniatureMesh::TrueShipFiles(Kind, Tag, Files);
		if (Files.Num() > 0 && !FMiniatureMesh::TrueShipsRead(Files))
		{
			return nullptr;
		}
		if (bOutMade)
		{
			*bOutMade = true;
		}
		TSharedPtr<FLeanShip> Made;
		if (const FMiniatureMesh::FTrueShip* Whole = Files.Num() > 0 ? FMiniatureMesh::TrueShip(Kind, Tag) : nullptr)
		{
			Made = MakeShared<FLeanShip>();
			Made->Long = Whole->Long;
			Made->Beam = Whole->Beam;
			Made->Model.FunnelTops = Whole->Model.FunnelTops;
			std::vector<double> Points, Facings;
			std::vector<uint8_t> Paints;
			const FMiniatureMesh& Of = Whole->Model;
			for (int32 K = 0; K < Of.Vertices.Num(); ++K)
			{
				Points.insert(Points.end(), { Of.Vertices[K].X, Of.Vertices[K].Y, Of.Vertices[K].Z });
				Facings.insert(Facings.end(), { Of.Normals[K].X, Of.Normals[K].Y, Of.Normals[K].Z });
				Paints.insert(Paints.end(), { Of.Colors[K].R, Of.Colors[K].G, Of.Colors[K].B, Of.Colors[K].A });
			}
			const std::vector<int32_t> Triangles(Of.Triangles.GetData(), Of.Triangles.GetData() + Of.Triangles.Num());
			const TheaterMapArmies::FFew Few = TheaterMapArmies::Thin(Points, Facings, Paints, Triangles, Cell);
			for (size_t K = 0; K < Few.Num(); ++K)
			{
				Made->Model.Vertices.Add(FVector(Few.Points[K * 3], Few.Points[K * 3 + 1], Few.Points[K * 3 + 2]));
				Made->Model.Normals.Add(FVector(Few.Facings[K * 3], Few.Facings[K * 3 + 1], Few.Facings[K * 3 + 2]));
				Made->Model.Colors.Add(FColor(Few.Paints[K * 4], Few.Paints[K * 4 + 1], Few.Paints[K * 4 + 2], Few.Paints[K * 4 + 3]));
			}
			Made->Model.Triangles.Append(Few.Triangles.data(), static_cast<int32>(Few.Triangles.size()));
		}
		return Kept.Add(Key, Made).Get();
	}

	/** The way a ship's bows point in the world: the map's east is +Y there, and its south -X. */
	FVector FrontOf(double Heads)
	{
		return FVector(-FMath::Sin(Heads), FMath::Cos(Heads), 0.0);
	}

	/** How a ship lies in the world: her bows, her right hand and her masts. Trim: down by the stern is more; List: over to her right is more; degrees. */
	struct FAxes
	{
		FVector Front, Side, Up;
		FAxes(double Heads, double Trim, double List)
		{
			const FVector Way = FrontOf(Heads), Right(-Way.Y, Way.X, 0.0);
			const double Nod = FMath::DegreesToRadians(Trim), Roll = FMath::DegreesToRadians(List);
			Front = Way * FMath::Cos(Nod) + FVector(0.0, 0.0, FMath::Sin(Nod));
			const FVector Level = FVector::CrossProduct(Front, Right);
			Up = Level * FMath::Cos(Roll) + Right * FMath::Sin(Roll);
			Side = FVector::CrossProduct(Up, Front);
		}
		FQuat Turn() const { return FMatrix(-Front, -Side, Up, FVector::ZeroVector).ToQuat(); }
		/** A point of her own model (bows toward -X, her right hand at -Y). */
		FVector Of(const FVector& Point) const { return -Front * Point.X - Side * Point.Y + Up * Point.Z; }
	};
}

// ---------------------------------------------------------------- where they are ----

Convoy::FLies FConvoySail::Middle(double Time) const
{
	const double Far = Along(Time);
	Convoy::FLies Out;
	Out.Heads = Convoy::Heads(Line, Far);
	Out.At = Convoy::On(Line, Far);
	const double Left = FMath::Exp(-FMath::Max(Time - SlidesSince, 0.0) / 9.0);
	Out.At.X += Slides.X * Left;
	Out.At.Y += Slides.Y * Left;
	return Out;
}

Convoy::FLies FConvoySail::Ship(int32 Which, double Time) const
{
	const Convoy::FLies Of = Middle(Time);
	const int32 Merchants = static_cast<int32>(Form.Ships.size());
	if (Which < Merchants)
	{
		if (Which == Form.Marked && IsStruck(Time))
		{
			return Wreck(Time).Lies;
		}
		const Convoy::FBerth& Berth = Form.Ships[static_cast<size_t>(Which)];
		return Convoy::Berthed(Of.At, Of.Heads, Berth.Ahead, Berth.Right);
	}
	const size_t Guard = static_cast<size_t>(Which - Merchants);
	const Convoy::FLies Station = Convoy::Weaves(Of.At, Of.Heads, Form.Guard[Guard], static_cast<int>(Guard), Own, Time);
	return StruckAt >= 0.0 ? Convoy::Escort(Strike, Guard, Time - StruckAt, Station) : Station;
}

// ---------------------------------------------------------------- the lanes ----

bool ACampaignMapActor::TrueConvoysAsked()
{
	static const bool bSaid = FParse::Param(FCommandLine::Get(), TEXT("TheaterTrueConvoys"));
	return (bSaid || CVarTrueConvoys.GetValueOnGameThread() != 0) && FMiniatureMesh::TrueShipsWanted();
}

void ACampaignMapActor::AskConvoys(const TArray<FViewLane>& Lanes)
{
	if (!Convoys.IsValid())
	{
		Convoys = MakeShared<FTheaterConvoys>();
	}
	FTheaterConvoys& Now = *Convoys;
	FString Key;
	for (const FViewLane& Lane : Lanes)
	{
		if (Lane.State == TEXT("open") || Lane.State == TEXT("raided"))
		{
			Key += FString::Printf(TEXT("%s%.0f,%.0f:%d;"), *Lane.State, Lane.Path.Num() > 0 ? Lane.Path[0].X : 0.0, Lane.Path.Num() > 0 ? Lane.Path[0].Y : 0.0, FMath::RoundToInt32(Lane.Flow * 10.0f));
		}
	}
	if (Key == Now.Key)
	{
		return;
	}
	Now.Key = Key;
	Now.bWarm = false;
	TArray<FTheaterConvoys::FLane> Before = MoveTemp(Now.Lanes);
	Now.Lanes.Reset();
	TArray<int32> Goes; // where each of the lanes of before is now
	Goes.Init(-1, Before.Num());
	for (const FViewLane& Lane : Lanes)
	{
		if ((Lane.State != TEXT("open") && Lane.State != TEXT("raided")) || Lane.Path.Num() < 2)
		{
			continue;
		}
		// (a lane that runs as it did keeps its way, and its convoys sail on)
		const int32 Was = Before.IndexOfByPredicate([&Lane](const FTheaterConvoys::FLane& Each) { return Each.Path == Lane.Path; });
		const int32 Is = Now.Lanes.AddDefaulted();
		if (Was != INDEX_NONE && Goes[Was] < 0)
		{
			Goes[Was] = Is;
			Now.Lanes[Is] = MoveTemp(Before[Was]);
			Before[Was].Path.Reset();
		}
		FTheaterConvoys::FLane& Each = Now.Lanes[Is];
		Each.Path = Lane.Path;
		Each.bRaided = Lane.State == TEXT("raided");
		Each.Flow = Lane.Flow;
		Each.Seed = static_cast<uint32>(FMath::RoundToInt32(Lane.Path[0].X * 7.0 + Lane.Path[0].Y * 31.0 + Lane.Path.Last().X * 13.0)) % 60000u + 1u;
	}
	for (const TSharedPtr<FConvoySail>& Sail : Now.Sails)
	{
		Sail->Lane = Goes.IsValidIndex(Sail->Lane) ? Goes[Sail->Lane] : INDEX_NONE; // (on a lane that is cut nobody sails any more: they go)
	}
}

bool ACampaignMapActor::ConvoysSeen() const
{
	return Convoys.IsValid() && Convoys->Sails.Num() > 0;
}

/** The way of the next lane that has none, on the game's own water: one a frame. */
void ACampaignMapActor::LayConvoyWays(FTheaterConvoys& Now)
{
	for (int32 K = 0; K < Now.Lanes.Num(); ++K)
	{
		FTheaterConvoys::FLane& Lane = Now.Lanes[K];
		if (Lane.bLaid)
		{
			continue;
		}
		THEATER_SPEED_SCOPE(LayConvoyWays);
		Lane.bLaid = true;
		const bool bShortWay = OverSeam();
		std::vector<Convoy::FSpot> Points;
		for (const FVector2D& Point : Lane.Path)
		{
			Points.push_back({ bShortWay && !Points.empty() ? NearX(Point.X, Points.back().X) : Point.X, Point.Y });
		}
		auto Wet = [this](double X, double Y)
		{
			const double On = LaidX(X);
			return Y > 2.0 && Y < Data.Height - 2.0 && (Data.bWorld || (On > 4.0 && On < Data.Width - 2.0)) && GroundAt(On, Y) <= 0.0f;
		};
		Lane.Way = Convoy::LayWay(Points, Wet);
		// (two lanes may share their last leg: the first has it, and the other's convoys end where they would meet)
		for (int32 Other = 0; Other < Now.Lanes.Num(); ++Other)
		{
			if (Other == K || !Now.Lanes[Other].bLaid || Now.Lanes[Other].Way.Laid.empty()) { continue; }
			const Convoy::FWay& Theirs = Now.Lanes[Other].Way;
			for (size_t P = 0; P < Lane.Way.Laid.size(); ++P)
			{
				for (const Convoy::FStretch& Stretch : Theirs.Stretches)
				{
					const double Last = FMath::Min(Stretch.To + Convoy::HalfLong, Theirs.Long());
					for (double Far = FMath::Max(Stretch.From - Convoy::HalfLong, 0.0); Far <= Last; Far += 8.0)
					{
						const Convoy::FSpot There = Convoy::On(Theirs.Laid, Far), Off = Lane.Way.Laid[P] - There;
						if (Off.X * Off.X + Off.Y * Off.Y < 24.0 * 24.0) { Lane.Way.Room[P] = 0.0; break; }
					}
				}
			}
		}
		Convoy::Stretch(Lane.Way);
		Now.LookedAt = -10.0; // (and bent round the fleets that lie on it)
		// ---- Whose destroyers, and whose submarines: by who holds the shore that the lane feeds.
		const FVector2D Port = Lane.Path.Last();
		double Least = 1e30;
		FString Holder;
		for (const FCampaignRegion& Region : Data.Regions)
		{
			const double Far = FVector2D::DistSquared(Region.Center, Port);
			if (Far < Least)
			{
				Least = Far;
				Holder = CampHolders.IsValidIndex(Region.Id) && !CampHolders[Region.Id].IsEmpty() ? CampHolders[Region.Id] : Region.Owner;
			}
		}
		Lane.Guards = Holder;
		const bool bAxis = Holder == TEXT("GER") || Holder == TEXT("ITA") || Holder == TEXT("JAP");
		Lane.Boats = Holder == TEXT("JAP") ? TEXT("USA") : bAxis ? TEXT("UK") : Data.bWorld && LaidX(Port.X) > Data.Width ? TEXT("JAP") : TEXT("GER");
		int32 Many = 0;
		for (const Convoy::FStretch& Stretch : Lane.Way.Stretches) { Many += Convoy::ManyOn(Stretch, Lane.Flow); }
		UE_LOG(LogTheater, Display, TEXT("Convoys (tc.Map.TrueConvoys): lane %d, %s, %.0f long: %d convoys on %d stretches of it, %s destroyers"), K, Lane.bRaided ? TEXT("raided") : TEXT("open"),
			Lane.Way.Long(), Many, static_cast<int32>(Lane.Way.Stretches.size()), *Holder);
		return;
	}
}

// ---------------------------------------------------------------- their ships ----

void ACampaignMapActor::DropConvoy(FConvoySail& Gone)
{
	TArray<TWeakObjectPtr<UProceduralMeshComponent>> All = { Gone.Body, Gone.Marked, Gone.Boat, Gone.Wake.Mesh, Gone.MarkedWake.Mesh };
	All.Append(Gone.Guards);
	for (const FConvoyFoam& Foam : Gone.GuardWakes) { All.Add(Foam.Mesh); }
	for (const TWeakObjectPtr<UProceduralMeshComponent>& Each : All)
	{
		if (UProceduralMeshComponent* Mesh = Each.Get()) { Mesh->DestroyComponent(); }
	}
	Gone.Made = 0;
}

void ACampaignMapActor::DropConvoys()
{
	if (Convoys.IsValid())
	{
		for (const TSharedPtr<FConvoySail>& Sail : Convoys->Sails) { DropConvoy(*Sail); }
		Convoys->Sails.Reset();
	}
}

/** The next of a convoy's meshes: false where it waits for a ship's file. Its parts: the merchantmen in one, the marked one, each escort, and then their wakes. */
bool ACampaignMapActor::MakeConvoy(FConvoySail& Sail)
{
	THEATER_SPEED_SCOPE(MakeConvoy);
	const FTheaterConvoys::FLane& Lane = Convoys->Lanes[Sail.Lane];
	const int32 Guards = static_cast<int32>(Sail.Form.Guard.size()), Merchants = static_cast<int32>(Sail.Form.Ships.size());
	auto Hold = [this](UProceduralMeshComponent* Mesh)
	{
		Mesh->SetupAttachment(Root);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false); // (a thing that moves and throws a shadow has every shadow near it drawn again each frame)
		Mesh->SetVisibility(false);
	};
	auto Hull = [&](const FMiniatureMesh& Model) -> UProceduralMeshComponent*
	{
		UProceduralMeshComponent* Mesh = UTheaterStillMesh::Make(this, TEXT("ConvoyShip"));
		Hold(Mesh);
		Mesh->CreateMeshSection(0, Model.Vertices, Model.Triangles, Model.Normals, TArray<FVector2D>(), Model.Colors, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, PieceMaterial);
		Mesh->RegisterComponent();
		return Mesh;
	};
	auto Lace = [&](FConvoyFoam& Out, FMiniatureMesh::FWakeMesh& Foam)
	{
		if (!GetWakeMaterial() || Foam.Vertices.Num() == 0)
		{
			return;
		}
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
		Hold(Mesh);
		Mesh->CreateMeshSection(0, Foam.Vertices, Foam.Triangles, Foam.Normals, Foam.UVs, Foam.Colors, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, GetWakeMaterial());
		Mesh->RegisterComponent();
		Out.Mesh = Mesh;
		Out.Points = MoveTemp(Foam.Vertices);
		Out.Inks = MoveTemp(Foam.Colors);
		Out.Beams = MoveTemp(Foam.Beams);
		if (Out.Beams.Num() > 0) { Out.Reads = MoveTemp(Foam.UVs); }
	};
	auto Kind = [&Sail](int32 Which) { return FString(NameOf[Sail.Form.Ships[static_cast<size_t>(Which)].Kind]); };
	const int32 Step = Sail.Made;
	if (Step == 0)
	{
		for (int32 K = 0; K < Merchants; ++K)
		{
			if (!LeanShip(Kind(K), FString())) { return false; }
		}
		if (!LeanShip(NameOf[Convoy::Destroyer], Lane.Guards)) { return false; }
		FMiniatureMesh All;
		Sail.Funnels.Reset();
		for (int32 K = 0; K < Merchants; ++K)
		{
			const FLeanShip& She = *LeanShip(Kind(K), FString());
			const Convoy::FBerth& Berth = Sail.Form.Ships[static_cast<size_t>(K)];
			Sail.Funnels.Add(She.Model.FunnelTops);
			if (K == Sail.Form.Marked) { continue; }
			const int32 First = All.Vertices.Num();
			const FVector Where(-Berth.Ahead / Convoy::Metre, -Berth.Right / Convoy::Metre, 0.0);
			for (const FVector& Point : She.Model.Vertices) { All.Vertices.Add(Point + Where); }
			All.Normals.Append(She.Model.Normals);
			All.Colors.Append(She.Model.Colors);
			for (const int32 Corner : She.Model.Triangles) { All.Triangles.Add(First + Corner); }
		}
		for (int32 K = 0; K < Guards; ++K) { Sail.Funnels.Add(LeanShip(NameOf[Convoy::Destroyer], Lane.Guards)->Model.FunnelTops); }
		Sail.Body = Hull(All);
	}
	else if (Step == 1)
	{
		if (Sail.Form.Marked >= 0) { Sail.Marked = Hull(LeanShip(Kind(Sail.Form.Marked), FString())->Model); }
	}
	else if (Step < 2 + Guards)
	{
		Sail.Guards.Add(Hull(LeanShip(NameOf[Convoy::Destroyer], Lane.Guards)->Model));
	}
	else
	{
		// (a merchantman makes less than ten knots: a short wake)
		FMiniatureMesh::FWakeMesh Foam;
		for (int32 K = 0; K < Merchants; ++K)
		{
			const FLeanShip& She = *LeanShip(Kind(K), FString());
			const Convoy::FBerth& Berth = Sail.Form.Ships[static_cast<size_t>(K)];
			if (K != Sail.Form.Marked)
			{
				FMiniatureMesh::LayWake(Foam, FVector(-Berth.Ahead / Convoy::Metre, -Berth.Right / Convoy::Metre, 0.0), FVector(-1.0, 0.0, 0.0), FVector(0.0, -1.0, 0.0), She.Long, She.Beam, 0.24, -1.0, -1.0);
			}
			else
			{
				FMiniatureMesh::FWakeMesh Hers;
				FMiniatureMesh::LayWake(Hers, FVector::ZeroVector, FVector(-1.0, 0.0, 0.0), FVector(0.0, -1.0, 0.0), She.Long, She.Beam, 0.24, -1.0, -1.0);
				Lace(Sail.MarkedWake, Hers);
			}
		}
		Lace(Sail.Wake, Foam);
		for (int32 K = 0; K < Guards; ++K)
		{
			const FLeanShip& She = *LeanShip(NameOf[Convoy::Destroyer], Lane.Guards);
			FMiniatureMesh::FWakeMesh Hers;
			FMiniatureMesh::LayWake(Hers, FVector::ZeroVector, FVector(-1.0, 0.0, 0.0), FVector(0.0, -1.0, 0.0), She.Long, She.Beam, 0.62, -1.0, -1.0);
			Lace(Sail.GuardWakes.AddDefaulted_GetRef(), Hers);
		}
	}
	++Sail.Made;
	return true;
}

// ---------------------------------------------------------------- moving them ----

bool ACampaignMapActor::StrikeConvoy(FTheaterConvoys& Now, FConvoySail& Sail, double Time)
{
	THEATER_SPEED_SCOPE(StrikeConvoy);
	auto Wet = [&](double X, double Y)
	{
		const double On = LaidX(X);
		if (Y < 3.0 || Y > Data.Height - 3.0 || (!Data.bWorld && (On < 4.0 || On > Data.Width - 3.0)) || GroundAt(On, Y) > 0.0f)
		{
			return false;
		}
		for (const FVector& Fleet : Now.Lying)
		{
			if (FVector2D::DistSquared(FVector2D(NearX(Fleet.X, X), Fleet.Y), FVector2D(X, Y)) < FMath::Square(Fleet.Z)) { return false; }
		}
		return true;
	};
	// (on the way as it is now, also if a fleet comes to lie on it meanwhile)
	const Convoy::FStrike Laid = Convoy::PlanStrike(Sail.Form, Sail.Own, [&](double After) { return Sail.Middle(Time + After); },
		[&](size_t Guard, double After)
		{
			const Convoy::FLies Of = Sail.Middle(Time + After);
			return Convoy::Weaves(Of.At, Of.Heads, Sail.Form.Guard[Guard], static_cast<int>(Guard), Sail.Own, Time + After);
		}, Wet);
	// (and only if the convoy is still on its way as all of it is decided)
	const double Decided = FMath::Max(Laid.UnderAt, Laid.bRises ? Laid.RisesAt + Convoy::RollLasts : Laid.bLaid ? Laid.Charges.back().Falls + 6.0 : 0.0);
	if (!Laid.bLaid || Sail.Along(Time) + Decided * Convoy::Pace > Sail.To)
	{
		return false;
	}
	Sail.Strike = Laid;
	Sail.StruckAt = Time;
	Sail.Heard = -1.0;
	Now.LastStrike = Time;
	++Now.Strikes;
	const FString Boats = Convoys->Lanes[Sail.Lane].Boats;
	const FLeanShip* Boat = Laid.bRises ? LeanShip(TEXT("Submarine"), Boats) : nullptr;
	if (Boat)
	{
		UProceduralMeshComponent* Mesh = UTheaterStillMesh::Make(this, TEXT("ConvoyShip"));
		Mesh->SetupAttachment(Root);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->SetVisibility(false);
		Mesh->CreateMeshSection(0, Boat->Model.Vertices, Boat->Model.Triangles, Boat->Model.Normals, TArray<FVector2D>(), Boat->Model.Colors, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, PieceMaterial);
		Mesh->RegisterComponent();
		Sail.Boat = Mesh;
	}
	UE_LOG(LogTheater, Display, TEXT("Convoys: a submarine strikes at the convoy of lane %d near %.0f, %.0f: a %s hit after %.1f s, %d depth charges%s"), Sail.Lane, Laid.Struck.At.X, Laid.Struck.At.Y,
		NameOf[Laid.Kind], Laid.HitAt, static_cast<int32>(Laid.Charges.size()), Laid.bRises ? TEXT(", and she is blown to the surface") : TEXT(""));
	return true;
}

void ACampaignMapActor::UpdateConvoys(const FVector& CameraFocus, float CameraDistance)
{
	UWorld* World = GetWorld();
	if (!Convoys.IsValid() || !World)
	{
		return;
	}
	if (!TrueConvoysAsked() || !Data.IsLoaded() || !TakeBillows())
	{
		DropConvoys();
		return;
	}
	FTheaterConvoys& Now = *Convoys;
	if (Now.Lanes.Num() == 0 && Now.Sails.Num() == 0)
	{
		return;
	}
	THEATER_SPEED_SCOPE(UpdateConvoys);
	++Now.Frames;
	LayConvoyWays(Now);
	// ---- Their ships' files are read on threads of their own from the first, and one model a frame is made of them.
	if (!Now.bWarm)
	{
		bool bMade = false, bAll = true;
		auto Warm = [&bMade, &bAll](const TCHAR* Kind, const FString& Tag) { bAll = !bMade && LeanShip(Kind, Tag, &bMade) && bAll; };
		for (int32 Kind = 0; Kind < 3; ++Kind) { Warm(NameOf[Kind], FString()); }
		for (const FTheaterConvoys::FLane& Lane : Now.Lanes)
		{
			if (!Lane.bLaid) { bAll = false; continue; }
			Warm(NameOf[Convoy::Destroyer], Lane.Guards);
			if (Lane.bRaided) { Warm(TEXT("Submarine"), Lane.Boats); }
		}
		Now.bWarm = bAll;
		if (bMade) { return; }
	}
	const double Time = World->GetTimeSeconds(), U = UnitScale;
	const float Passed = static_cast<float>(FMath::Clamp(Time - Now.Ticked, 0.0, 0.1)); // (the map may be brought up to date twice in a frame)
	Now.Ticked = Time;
	const FVector2D Looking = WorldToMap(CameraFocus);
	const bool bBothSides = OverSeam();
	auto SeenX = [this, bBothSides, &Looking](double X) { return bBothSides ? NearX(X, Looking.X) : LaidX(X); };
	auto OffEye = [&](const Convoy::FSpot& At) { return FVector2D(SeenX(At.X) - Looking.X, At.Y - Looking.Y).Size(); };
	// ---- The fleets, looked for once a second: a way goes round those that lie on it.
	TArray<FVector, TInlineAllocator<8>> Marching;
	for (const TPair<int32, TObjectPtr<AArmyPiece>>& Pair : FleetPieces)
	{
		if (Pair.Value && Pair.Value->IsMarching())
		{
			const FVector2D At = WorldToMap(Pair.Value->GetActorLocation());
			Marching.Add(FVector(At.X, At.Y, 24.0));
		}
	}
	if (SeaFight.IsValid())
	{
		const FVector2D At = WorldToMap(SeaFight->Middle);
		Marching.Add(FVector(At.X, At.Y, 0.55 * SeaFight->Wide / U + 20.0));
	}
	if (Time - Now.LookedAt > 1.0 || Time < Now.LookedAt)
	{
		Now.LookedAt = Time;
		TArray<FVector> Lying;
		for (const TPair<int32, TObjectPtr<AArmyPiece>>& Pair : FleetPieces)
		{
			if (Pair.Value && !Pair.Value->IsMarching())
			{
				const FVector2D At = WorldToMap(Pair.Value->GetRestLocation());
				Lying.Add(FVector(FMath::RoundToDouble(At.X), FMath::RoundToDouble(At.Y), FMath::RoundToDouble(10.5 * FMath::Max(1.0, static_cast<double>(Pair.Value->GetActorScale3D().X)))));
			}
		}
		Lying.Sort([](const FVector& A, const FVector& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
		bool bUnbent = false; // (a way that was laid since the last look)
		for (const FTheaterConvoys::FLane& Lane : Now.Lanes) { bUnbent |= Lane.bLaid && Lane.Way.At.empty() && !Lane.Way.Laid.empty(); }
		if (Lying != Now.Lying || bUnbent || Now.Sails.Num() == 0)
		{
			Now.Lying = Lying;
			for (FTheaterConvoys::FLane& Lane : Now.Lanes)
			{
				if (!Lane.bLaid || Lane.Way.Laid.empty()) { continue; }
				std::vector<Convoy::FLying> There;
				const double Middle = Lane.Way.Laid[Lane.Way.Laid.size() / 2].X;
				for (const FVector& Fleet : Lying) { There.push_back({ { bBothSides ? NearX(Fleet.X, Middle) : Fleet.X, Fleet.Y }, Fleet.Z }); }
				Convoy::PastFleets(Lane.Way, There);
			}
			for (const TSharedPtr<FConvoySail>& Sail : Now.Sails)
			{
				// (nobody jumps: it goes over to its new way by and by; one that is attacked keeps the way it was attacked on)
				const bool bFights = Sail->StruckAt >= 0.0 && Time - Sail->StruckAt < Sail->Strike.Until;
				if (!bFights && Now.Lanes.IsValidIndex(Sail->Lane))
				{
					const Convoy::FSpot Was = Sail->Middle(Time).At;
					Sail->Line = Now.Lanes[Sail->Lane].Way.At;
					const Convoy::FSpot Will = Convoy::On(Sail->Line, Sail->Along(Time));
					Sail->Slides = FVector2D(Was.X - Will.X, Was.Y - Will.Y);
					Sail->SlidesSince = Time;
				}
			}
		}
	}
	// ---- Which of them are near the eye.
	const double Reach = FMath::Clamp(0.62 * CameraDistance / U, 60.0, 520.0);
	const int32 Most = FMath::Clamp(CVarConvoysMost.GetValueOnGameThread(), 0, 8);
	for (const TSharedPtr<FConvoySail>& Sail : Now.Sails) { Sail->bWanted = false; }
	const bool bCalled = CVarConvoyStrikes.GetValueOnGameThread() > 1 && CameraDistance < StruckFrom && Now.Sails.Num() == 0;
	for (int32 L = 0; L < Now.Lanes.Num() && bPiecesShown && CameraDistance < SeenFrom; ++L)
	{
		FTheaterConvoys::FLane& Lane = Now.Lanes[L];
		if (!Lane.bLaid || Lane.Way.At.empty()) { continue; }
		for (int32 S = 0; S < static_cast<int32>(Lane.Way.Stretches.size()) && bCalled; ++S)
		{
			// (for a picture: its first convoy comes to the place that is looked at, a little before it)
			const Convoy::FStretch& Stretch = Lane.Way.Stretches[static_cast<size_t>(S)];
			double Nearest = 0.2 * CameraDistance / U, Place = -1.0;
			for (double Far = Stretch.From + 1.0; Far < Stretch.To - 30.0; Far += 2.0)
			{
				const double Off = OffEye(Convoy::On(Lane.Way.At, Far));
				if (Off < Nearest) { Nearest = Off; Place = Far; }
			}
			if (Place < 0.0) { continue; }
			uint32 Own = 0;
			Lane.Early = 0.0;
			const double Is = Convoy::Along(Stretch, Convoy::ManyOn(Stretch, Lane.Flow), 0, Time, Lane.Seed + static_cast<uint32>(S) * 17u, Own);
			Lane.Early = (FMath::Max(Place - 7.0, Stretch.From + 1.0) - Is) / Convoy::Pace;
			break;
		}
		for (int32 S = 0; S < static_cast<int32>(Lane.Way.Stretches.size()); ++S)
		{
			const Convoy::FStretch& Stretch = Lane.Way.Stretches[static_cast<size_t>(S)];
			const int32 Many = Convoy::ManyOn(Stretch, Lane.Flow);
			for (int32 N = 0; N < Many; ++N)
			{
				uint32 Own = 0;
				const double Far = Convoy::Along(Stretch, Many, N, Time + Lane.Early, Lane.Seed + static_cast<uint32>(S) * 17u, Own);
				if (OffEye(Convoy::On(Lane.Way.At, Far)) > Reach + 22.0) { continue; }
				const TSharedPtr<FConvoySail>* There = Now.Sails.FindByPredicate([&](const TSharedPtr<FConvoySail>& Each) { return Each->Lane == L && Each->Stretch == S && Each->Own == Own; });
				if (There)
				{
					(*There)->bWanted = true;
				}
				else if (Now.Sails.Num() < Most && Far < Stretch.To - 6.0)
				{
					TSharedPtr<FConvoySail> Sail = MakeShared<FConvoySail>();
					Sail->Lane = L;
					Sail->Stretch = S;
					Sail->Nth = N;
					Sail->Own = Own;
					Sail->From = Stretch.From;
					Sail->To = Stretch.To;
					Sail->Began = Time - (Far - Stretch.From) / Convoy::Pace;
					Sail->Form = Convoy::Form(Own, Stretch.bBroad, Lane.bRaided);
					if (!Lane.bRaided) { Sail->Form.Marked = -1; }
					Sail->Parts = 3 + static_cast<int32>(Sail->Form.Guard.size());
					Sail->Line = Lane.Way.At;
					Sail->bWanted = true;
					Now.Sails.Add(Sail);
				}
			}
		}
	}
	// (one that is attacked is not forgotten while the eye is elsewhere: a ship that burned a moment ago would be whole again)
	for (const TSharedPtr<FConvoySail>& Sail : Now.Sails)
	{
		Sail->bWanted |= Sail->Lane >= 0 && Sail->StruckAt >= 0.0 && Time - Sail->StruckAt < Sail->Strike.Until && Sail->Along(Time) < Sail->To && bPiecesShown && CameraDistance < SeenFrom;
	}
	// ---- And each as the clock has it.
	const double M = Convoy::Metre * U;
	const bool bCarried = CameraDistance < 2700.0f;
	bool bMade = false;
	auto Show = [](UProceduralMeshComponent* Mesh, bool bShown)
	{
		if (Mesh && Mesh->IsVisible() != bShown) { Mesh->SetVisibility(bShown); }
	};
	for (int32 Index = Now.Sails.Num() - 1; Index >= 0; --Index)
	{
		FConvoySail& Sail = *Now.Sails[Index];
		if (Sail.Made < Sail.Parts)
		{
			if (!Sail.bWanted)
			{
				DropConvoy(Sail);
				Now.Sails.RemoveAt(Index);
				continue;
			}
			if (!bMade) { bMade = MakeConvoy(Sail); }
			continue; // (it comes when all of it is there)
		}
		const Convoy::FLies Middle = Sail.Middle(Time);
		Sail.bFouled = false;
		for (const FVector& Fleet : Marching)
		{
			Sail.bFouled |= FVector2D::DistSquared(FVector2D(SeenX(Fleet.X), Fleet.Y), FVector2D(SeenX(Middle.At.X), Middle.At.Y)) < FMath::Square(Fleet.Z);
		}
		const bool bStands = Sail.bWanted && !Sail.bFouled;
		Sail.Shown = FMath::Clamp(Sail.Shown + (bStands ? Passed : -Passed) / static_cast<float>(Grows), 0.0f, 1.0f);
		if (!Sail.bWanted && Sail.Shown <= 0.0f)
		{
			DropConvoy(Sail);
			Now.Sails.RemoveAt(Index);
			continue;
		}
		// ---- A submarine: once at most for a convoy, while it is looked at from near by, and not one right after the other.
		const int32 Strikes = CVarConvoyStrikes.GetValueOnGameThread();
		if (Sail.StruckAt < 0.0 && Sail.Lane >= 0 && Sail.Form.Marked >= 0 && !Sail.bThought && Sail.Shown >= 1.0f && Strikes > 0 && CameraDistance < StruckFrom)
		{
			const bool bSeen = OffEye(Middle.At) < 0.24 * CameraDistance / U + 4.0;
			Sail.Watched = bSeen ? Sail.Watched + Passed : 0.0;
			if (Sail.Watched > (Strikes > 1 ? 0.2 : 1.8) && (Strikes > 1 || Time - Now.LastStrike > StrikesApart))
			{
				// (the first of a sitting always; then by how much of the lane's cargo is lost. Where the shore is too near for it, again a little farther on)
				const double Lost = 1.0 - Now.Lanes[Sail.Lane].Flow;
				const bool bMeant = Now.Strikes == 0 || Strikes > 1 || Convoy::Dice(Sail.Own, 7u) < FMath::Clamp(0.5 + 1.6 * Lost, 0.0, 0.95);
				Sail.bThought = !bMeant || StrikeConvoy(Now, Sail, Time) || ++Sail.Tries >= 8;
				Sail.Watched = -1.2;
			}
		}
		if (Sail.StruckAt >= 0.0) { SoundConvoy(Sail, Time, CameraDistance); }
		// ---- Every ship where she is.
		const bool bShown = Sail.Shown > 0.02f && bPiecesShown;
		const FVector Size(M, M, M * FMath::Max(static_cast<double>(Sail.Shown), 0.02));
		const bool bInView = OffEye(Middle.At) < 0.5 * CameraDistance / U + 14.0;
		auto Place = [&](const Convoy::FLies& Lies, double Under) { return MapToWorld(SeenX(Lies.At.X), Lies.At.Y, 0.02) - FVector(0.0, 0.0, Under * M); };
		/** Her foam: flat on the water, its picture where it lay as she runs on, and as strong as the way she makes. */
		auto Carry = [&](FConvoyFoam& Foam, const Convoy::FLies& Lies, double Runs, double Strong, int32 Turn)
		{
			UProceduralMeshComponent* Mesh = Foam.Mesh.Get();
			if (!Mesh) { return; }
			Foam.Ran += Runs * Passed / Convoy::Metre;
			const double Much = FMath::RoundToDouble(FMath::Clamp(Strong * Sail.Shown, 0.0, 1.0) * 14.0) / 14.0;
			Show(Mesh, bShown && Much > 0.03);
			if (!Mesh->IsVisible()) { return; }
			Mesh->SetWorldTransform(FTransform(FAxes(Lies.Heads, 0.0, 0.0).Turn(), Place(Lies, 0.0) + FVector(0.0, 0.0, 0.012 * U), FVector(M)));
			TArray<FVector2D> Reads;
			TArray<FColor> Inks;
			if (bCarried && bInView && Foam.Reads.Num() > 0 && (Now.Frames + Turn) % 2 == 0)
			{
				Reads = Foam.Reads;
				for (int32 K = 0; K < Reads.Num(); ++K) { Reads[K].X -= FMath::Fmod(Foam.Ran / FMath::Max(static_cast<double>(Foam.Beams[K]), 0.1), 12.0); }
			}
			if (Much != Foam.Shown)
			{
				Foam.Shown = Much;
				Inks = Foam.Inks;
				for (FColor& Ink : Inks) { Ink.A = static_cast<uint8>(FMath::RoundToInt32(Ink.A * Much)); }
			}
			if (Reads.Num() > 0 || Inks.Num() > 0) { Mesh->UpdateMeshSection(0, Foam.Points, TArray<FVector>(), Reads, Inks, TArray<FProcMeshTangent>()); }
		};
		if (UProceduralMeshComponent* Body = Sail.Body.Get())
		{
			Show(Body, bShown);
			if (bShown) { Body->SetWorldTransform(FTransform(FAxes(Middle.Heads, 0.0, 0.0).Turn(), Place(Middle, 0.0), Size)); }
			Carry(Sail.Wake, Middle, Convoy::Pace, 0.86, 0);
		}
		if (UProceduralMeshComponent* Body = Sail.Marked.Get())
		{
			const bool bHit = Sail.IsStruck(Time);
			const Convoy::FWreck Lies = bHit ? Sail.Wreck(Time) : Convoy::FWreck{ Sail.Ship(Sail.Form.Marked, Time) };
			Show(Body, bShown && !Lies.bGone);
			if (Body->IsVisible())
			{
				const double Rolls = 1.1 * FMath::Sin(0.7 * Time + 1.3);
				Body->SetWorldTransform(FTransform(FAxes(Lies.Lies.Heads, Lies.Trim, Lies.List * Sail.Strike.Side + Rolls).Turn(), Place(Lies.Lies, Lies.Under), Size));
			}
			Carry(Sail.MarkedWake, Lies.Lies, Convoy::Pace * Lies.Runs, Lies.bGone ? 0.0 : 0.86 * Lies.Runs, 1);
		}
		const int32 Merchants = static_cast<int32>(Sail.Form.Ships.size());
		for (int32 K = 0; K < Sail.Guards.Num(); ++K)
		{
			UProceduralMeshComponent* Body = Sail.Guards[K].Get();
			if (!Body) { continue; }
			const Convoy::FLies Lies = Sail.Ship(Merchants + K, Time), Soon = Sail.Ship(Merchants + K, Time + 0.1);
			const double Runs = Convoy::Size(Soon.At - Lies.At) / 0.1, Turns = Convoy::Turned(Soon.Heads - Lies.Heads) / 0.1; // (map units and radians a second)
			Show(Body, bShown);
			if (bShown)
			{
				// (she leans out of a turn at speed, nods into the swell and rolls)
				const double Leans = FMath::Clamp(-9.0 * Turns * Runs, -11.0, 11.0) + 2.2 * FMath::Sin(0.95 * Time + 2.1 * K), Nods = 1.1 * FMath::Sin(1.3 * Time + 1.7 * K) + 1.4 * FMath::Max(Runs - 1.0, 0.0);
				Body->SetWorldTransform(FTransform(FAxes(Lies.Heads, Nods, Leans).Turn(), Place(Lies, 0.0), Size));
			}
			if (Sail.GuardWakes.IsValidIndex(K)) { Carry(Sail.GuardWakes[K], Lies, Runs, 0.62 + 0.38 * Convoy::Smooth(0.6, 1.7, Runs), K); }
		}
		if (UProceduralMeshComponent* Body = Sail.Boat.Get())
		{
			const Convoy::FBoat Lies = Convoy::Risen(Sail.Strike, Time - Sail.StruckAt);
			Show(Body, bShown && Lies.bSeen);
			if (Body->IsVisible()) { Body->SetWorldTransform(FTransform(FAxes(Lies.Lies.Heads, Lies.Trim, Lies.List).Turn(), Place(Lies.Lies, Lies.Under), FVector(M))); }
			if (Time - Sail.StruckAt > Sail.Strike.RisesAt + Convoy::RollLasts)
			{
				Body->DestroyComponent();
				Sail.Boat = nullptr;
			}
		}
	}
}

void ACampaignMapActor::SoundConvoy(FConvoySail& Sail, double Time, float CameraDistance)
{
	// (few and deep, and softer from high up: the blow, and each pattern of charges as one long roll)
	const double Since = Sail.Heard, Then = Time - Sail.StruckAt;
	Sail.Heard = Then;
	const float Near = FMath::Clamp(1.15f - CameraDistance / 4600.0f, 0.0f, 1.0f);
	if (Near < 0.1f || Sail.Shown < 0.5f)
	{
		return;
	}
	auto IsNow = [Since, Then](double At) { return At > Since && At <= Then; };
	if (IsNow(Sail.Strike.HitAt))
	{
		CampaignSounds::Play(this, TEXT("explosion"), (Sail.Strike.Kind == Convoy::Tanker ? 0.62f : 0.50f) * Near, Sail.Strike.Kind == Convoy::Tanker ? 0.66f : 0.74f);
	}
	double Last = -10.0;
	for (const Convoy::FCharge& Charge : Sail.Strike.Charges)
	{
		if (Charge.Falls - Last > 3.0 && IsNow(Charge.Falls + Convoy::Deep)) { CampaignSounds::Play(this, TEXT("explosion"), 0.34f * Near, 0.52f); }
		if (Charge.Falls - Last > 3.0) { Last = Charge.Falls; }
	}
}

// ---------------------------------------------------------------- what is drawn in the smoke ----

void ACampaignMapActor::DrawConvoys(const FRaidBrush& Brush) const
{
	if (!Convoys.IsValid() || !bPiecesShown)
	{
		return;
	}
	THEATER_SPEED_SCOPE(DrawConvoys);
	const FTheaterConvoys& Now = *Convoys;
	const double M = Convoy::Metre * UnitScale, Time = Brush.Now, U = UnitScale;
	const FVector2D Looking = WorldToMap(Brush.Focus);
	const bool bBothSides = OverSeam(), bClose = Brush.Distance < 2600.0;
	const FVector Aside(-Brush.Downwind.Y, Brush.Downwind.X, 0.0);
	const FLinearColor White(0.93f, 0.97f, 0.98f);
	for (const TSharedPtr<FConvoySail>& Each : Now.Sails)
	{
		const FConvoySail& Sail = *Each;
		if (Sail.Made < Sail.Parts || Sail.Shown < 0.5f)
		{
			continue;
		}
		const Convoy::FSpot Middle = Sail.Middle(Time).At;
		const double Shift = (bBothSides ? NearX(Middle.X, Looking.X) : LaidX(Middle.X)) - Middle.X;
		if (FVector2D(Middle.X + Shift - Looking.X, Middle.Y - Looking.Y).Size() > 0.55 * Brush.Distance / U + 24.0)
		{
			continue;
		}
		const float Left = FMath::Clamp(2.0f * Sail.Shown - 1.0f, 0.0f, 1.0f);
		auto OnWater = [&](const Convoy::FSpot& At, double Lift = 0.0) { return MapToWorld(At.X + Shift, At.Y, 0.02) + FVector(0.0, 0.0, Lift * M); };
		auto Draws = [&](const FVector& At, double Big, float Thin)
		{
			return [&Brush, At, Big, Aside, Left, Thin](Shape::EKindOfPuff Kind, double Down, double Beside, double Rise, double Radius, double Red, double Green, double Blue, double Alpha, double Worn, uint32 Which)
			{
				const FVector Where = At + Brush.Downwind * (Down * Big) + Aside * (Beside * Big) + FVector(0.0, 0.0, Rise * Big);
				const FLinearColor Ink(static_cast<float>(Red), static_cast<float>(Green), static_cast<float>(Blue));
				if (Kind == Shape::Glow) { Brush.Light(Where, Radius * Big, Ink, Left * Thin * static_cast<float>(Alpha)); }
				else if (Radius > 1e-4) { Brush.Lump(Where, Radius * Big, Ink, Left * Thin * static_cast<float>(Alpha), Worn, Which); }
			};
		};
		const int32 Merchants = static_cast<int32>(Sail.Form.Ships.size());
		const bool bAttack = Sail.StruckAt >= 0.0 && Sail.Strike.bLaid;
		const double Then = bAttack ? Time - Sail.StruckAt : -1.0;
		// ---- Their funnels: coal smoke, low and long. Each puff stays where it was given off, and drifts from there.
		if (Brush.Distance < 5600.0)
		{
			const double Every = bClose ? 1.15 : 2.3, Lasts = 11.0;
			for (int32 K = 0; K < Sail.Funnels.Num(); ++K)
			{
				const bool bGuard = K >= Merchants;
				if (Sail.Funnels[K].Num() == 0 || (!bGuard && Convoy::Dice(Sail.Own, 300u + static_cast<uint32>(K)) > 0.72) || (K == Sail.Form.Marked && Sail.IsStruck(Time - Lasts)))
				{
					continue;
				}
				const double Phase = Every * Convoy::Dice(Sail.Own, 330u + static_cast<uint32>(K));
				const FVector Funnel = Sail.Funnels[K][0];
				Brush.NewHeap(OnWater(Sail.Ship(K, Time).At, Funnel.Z));
				for (long long N = static_cast<long long>(FMath::CeilToDouble((Time - Lasts - Phase) / Every)); N * Every + Phase <= Time; ++N)
				{
					const double Born = static_cast<double>(N) * Every + Phase, Age = Time - Born, Share = Age / Lasts;
					if (Share >= 1.0 || (K == Sail.Form.Marked && Sail.IsStruck(Born))) { continue; }
					const Convoy::FLies Lay = Sail.Ship(K, Born);
					const uint32 Dice = Sail.Own * 31u + static_cast<uint32>(K) * 1009u + static_cast<uint32>(N);
					const double Sways = Convoy::Dice(Dice, 3u) - 0.5;
					const FVector At = OnWater(Lay.At) + (FAxes(Lay.Heads, 0.0, 0.0).Of(Funnel) + Brush.Downwind * (6.0 * Age) + Aside * (14.0 * Sways * Share) + FVector(0.0, 0.0, 3.4 * Age * (1.0 - 0.45 * Share))) * M;
					const float Thick = (bGuard ? 0.42f : 0.78f) * Left * static_cast<float>(FMath::Min(1.0, 4.0 * Age) * FMath::Pow(1.0 - Share, 1.05));
					Brush.Lump(At, (bGuard ? 5.4 : 8.4) * (1.0 + 4.0 * Share) * M, FMath::Lerp(FLinearColor(0.22f, 0.21f, 0.20f), FLinearColor(0.62f, 0.61f, 0.595f), static_cast<float>(Convoy::Smooth(0.0, 0.5, Share))), Thick, 0.15 + 0.7 * Share, Dice);
				}
			}
		}
		if (!bAttack || Then > FMath::Max(Sail.Strike.Until, Sail.Strike.UnderAt + SmokeLasts))
		{
			continue;
		}
		const Convoy::FStrike& Strike = Sail.Strike;
		// ---- The periscope's feather, and the white lines that run in from it.
		const double Fine = FMath::Max(0.045 * U, 0.00042 * Brush.Distance);
		if (Then < 3.4)
		{
			const FVector Goes = FrontOf(Strike.BoatHeads);
			const float Seen = 0.55f * Left * static_cast<float>(Convoy::Smooth(0.0, 0.5, Then) * (1.0 - Convoy::Smooth(2.4, 3.4, Then)));
			Brush.NewHeap(OnWater(Strike.Boat));
			Brush.Streak(OnWater(Strike.Boat, 0.4) - Goes * (0.30 * U), Goes, 0.42 * U, 1.3 * Fine, White, Seen);
		}
		for (const Convoy::FTrack& Track : Strike.Tracks)
		{
			const double Age = Then - Track.Fires, Runs = Track.Ends - Track.Fires;
			if (Age < 0.0 || Age > Runs + 4.0) { continue; }
			const Convoy::FSpot Way = Track.To - Track.From;
			const double Long = FMath::Max(Convoy::Size(Way), 0.1), Head = FMath::Min(Age, Runs) / Runs * Long;
			const FVector Along = FrontOf(FMath::Atan2(Way.Y, Way.X));
			constexpr double Piece = 0.8;
			Brush.NewHeap(OnWater(Track.From + Way * (Head / Long)));
			for (double Back = 0.0; Back < Head; Back += Piece)
			{
				// (the bubbles come up behind it, and spread and thin where it ran)
				const double Since = Age - (Head - Back) / Long * Runs;
				const float Seen = 0.72f * Left * static_cast<float>((1.0 - Convoy::Smooth(0.6, 4.2, Since)) * Convoy::Smooth(0.0, 0.10, Since));
				if (Seen > 0.02f) { Brush.Streak(OnWater(Track.From + Way * ((Head - Back - 0.5 * Piece) / Long), 0.3), Along, 0.62 * Piece * U, Fine * (1.0 + 0.55 * Since), White, Seen); }
			}
		}
		// ---- The blow: a column up her side, fire in it; and she burns until the sea closes over her.
		const double Age = Then - Strike.HitAt;
		if (Age >= 0.0)
		{
			const bool bOil = Strike.Kind == Convoy::Tanker;
			const double Long = Convoy::LongOf(Strike.Kind);
			const uint32 Own = Sail.Own * 311u;
			const FAxes Before(Strike.Struck.Heads, 0.0, 0.0);
			const FVector Side(-0.04 * Long, -9.0 * Strike.Side, 2.0); // (in her own model: her right hand is at -Y)
			const FVector Foot = OnWater(Strike.Struck.At) + Before.Of(Side) * M;
			if (Age < Shape::SplashLasts)
			{
				Brush.NewHeap(Foot);
				Shape::Splash(Age, Own + 5u, bClose, Draws(Foot, 26.0 * M, 1.0f));
				Shape::Splash(Age - 0.12, Own + 9u, bClose, Draws(Foot + Before.Of(FVector(13.0, 0.0, 0.0)) * M, 14.0 * M, 0.9f));
			}
			if (Age < Shape::BurstLasts)
			{
				for (int32 B = 0; B < (bOil ? 3 : 2); ++B)
				{
					const double Since = Age - 0.34 * B;
					if (Since < 0.0) { continue; }
					const FVector At = Foot + Before.Of(FVector((B == 1 ? 22.0 : -17.0 * B), 7.0 * Strike.Side, 7.0)) * M;
					Brush.NewHeap(At);
					Shape::Burst(Since, Own + static_cast<uint32>(B) * 3u, bClose ? 1.0 : 0.0, Draws(At, (bOil ? 21.0 : 13.0) * (B == 0 ? 1.0 : 0.75) * M, 1.0f));
				}
			}
			if (Age < 0.34) { Brush.Light(Foot, (bOil ? 95.0 : 62.0) * M, FLinearColor(1.0f, 0.62f, 0.27f), 0.50f * Left * static_cast<float>(1.0 - Age / 0.34)); }
			const Convoy::FWreck Lies = Sail.Wreck(Time);
			const double Under = Strike.UnderAt - Strike.HitAt, Out = 0.84 * Under; // (the sea puts it out before she is gone)
			auto Deck = [&](double At, const FVector& Spot)
			{
				const Convoy::FWreck Lay = Convoy::Wrecked(Strike, Strike.HitAt + At);
				return OnWater(Lay.Lies.At, -Lay.Under) + FAxes(Lay.Lies.Heads, Lay.Trim, Lay.List * Strike.Side).Of(Spot) * M;
			};
			const double Water = OnWater(Strike.Struck.At).Z;
			for (int32 B = 0; B < 2; ++B)
			{
				const FVector Spot((B == 0 ? -0.05 : 0.13) * Long, -2.0 * Strike.Side, 9.0);
				const double Much = (bOil ? 1.0 : 0.66) * (B == 0 ? 1.0 : 0.72), Lit = 0.3 + 1.1 * B, Every = bClose ? 0.55 : 1.1, Lasts = bOil ? SmokeLasts : 0.72 * SmokeLasts;
				Brush.NewHeap(Deck(FMath::Min(Age, Out), Spot));
				const long long Last = static_cast<long long>(FMath::FloorToDouble((FMath::Min(Age, Out) - Lit) / Every));
				for (long long N = FMath::Max<long long>(0, static_cast<long long>(FMath::CeilToDouble((Age - Lasts - Lit) / Every))); N <= Last; ++N)
				{
					const double Born = Lit + static_cast<double>(N) * Every, Aged = Age - Born, Share = Aged / Lasts;
					if (Share >= 1.0 || Aged < 0.0) { continue; }
					const uint32 Dice = Own * 7u + static_cast<uint32>(B) * 5003u + static_cast<uint32>(N);
					const double Sways = Convoy::Dice(Dice, 3u) - 0.5, Lifts = 0.8 + 0.4 * Convoy::Dice(Dice, 4u);
					FVector At = Deck(Born, Spot);
					At.Z = FMath::Max(At.Z, Water);
					At += (Brush.Downwind * (12.0 * Aged) + Aside * (46.0 * Sways * Share) + FVector(0.0, 0.0, 9.5 * Lifts * Aged * (1.0 - 0.5 * Share))) * M;
					const float Dies = static_cast<float>(1.0 - 0.8 * Convoy::Smooth(Out - 3.0, Out, Born));
					Brush.Lump(At, Much * 12.0 * (1.0 + 3.9 * FMath::Pow(Share, 0.8)) * M, FMath::Lerp(FLinearColor(0.062f, 0.057f, 0.053f), FLinearColor(0.31f, 0.295f, 0.28f), static_cast<float>(Convoy::Smooth(0.0, 0.7, Share))),
						0.95f * Left * Dies * static_cast<float>(FMath::Min(1.0, 6.0 * Aged) * FMath::Pow(1.0 - Share, 1.35)), 0.12 + 0.74 * Share, Dice);
				}
				if (Age > Lit && Age < Out)
				{
					const FVector At = Deck(Age, Spot);
					const float Strong = Left * static_cast<float>(Convoy::Smooth(Lit, Lit + 0.9, Age) * (1.0 - Convoy::Smooth(Out - 2.2, Out, Age)) * Convoy::Smooth(-1.0 * M, 2.0 * M, At.Z - Water));
					if (Strong > 0.02f)
					{
						Brush.Blaze(At, static_cast<int32>((Own + static_cast<uint32>(B) * 17u) % 9973u), Much * 15.0 * M, Strong);
						if (bClose) { Brush.Light(At + FVector(0.0, 0.0, 4.0 * M), 34.0 * Much * M, FLinearColor(1.0f, 0.42f, 0.12f), 0.16f * Strong * static_cast<float>(Shape::Flickers(Time, Own % 97u))); }
					}
				}
			}
			// (the water that boils over her as she goes, and the oil she leaves)
			const double Share = Age / FMath::Max(Under, 0.1), Comes = Convoy::Smooth(0.45, 0.8, Share), Goes = 1.0 - Convoy::Smooth(Under + 0.5, Under + 6.0, Age);
			const FVector Over = OnWater(Lies.Lies.At, 0.6), Line = FrontOf(Lies.Lies.Heads);
			if (Share > 0.3) { Brush.Shade(Over, (24.0 + 26.0 * Convoy::Smooth(0.3, 1.3, Share)) * M, 0.42f * Left * static_cast<float>(Convoy::Smooth(0.3, 0.8, Share) * (1.0 - Convoy::Smooth(Under + 4.0, Under + 12.0, Age)))); }
			if (Comes * Goes > 0.0)
			{
				Brush.NewHeap(Over);
				const int32 Many = bClose ? 26 : 10;
				for (int32 J = 0; J < Many; ++J)
				{
					const uint32 Dice = Own * 13u + static_cast<uint32>(J);
					const double Far = (J + 0.5) / Many - 0.5, Hand = J % 2 == 0 ? 1.0 : -1.0, Boils = FMath::Frac(0.5 * Time + Convoy::Dice(Dice, 1u)), Narrows = Share < 1.0 ? 1.0 : 0.6;
					const FVector At = Over + (Line * (Far * 0.9 * Narrows * Long) + FVector(-Line.Y, Line.X, 0.0) * (Hand * (3.0 + 13.0 * Convoy::Dice(Dice, 2u)))) * M;
					Brush.Lump(At, 10.0 * (0.65 + 0.9 * Boils) * M, White, 0.92f * Left * static_cast<float>(Comes * Goes * FMath::Min(1.0, 4.0 * Boils) * FMath::Pow(1.0 - Boils, 0.6)), 0.15 + 0.6 * Boils, Dice);
				}
			}
		}
		// ---- Depth charges: a small splash as each falls; then the sea jumps white over it, and a broad column stands up.
		for (size_t K = 0; K < Strike.Charges.size(); ++K)
		{
			const Convoy::FCharge& Charge = Strike.Charges[K];
			const double Fell = Then - Charge.Falls, Up = Fell - Convoy::Deep;
			if (Fell < 0.0) { break; }
			if (Up > Shape::SplashLasts + 0.3) { continue; }
			const uint32 Own = Sail.Own * 53u + static_cast<uint32>(K) * 19u;
			const FVector At = OnWater(Charge.At, 0.3);
			Brush.NewHeap(At);
			if (Up < 0.0)
			{
				if (bClose) { Shape::Splash(Fell, Own, false, Draws(At, 2.4 * M, 0.8f)); }
				continue;
			}
			const double Big = Charge.Big * M;
			if (Up < 0.22) { Brush.Light(At, 17.0 * Big, FLinearColor(0.72f, 0.90f, 0.95f), 0.42f * Left * static_cast<float>(1.0 - Up / 0.22)); }
			const float Lies = 0.72f * Left * static_cast<float>(Convoy::Smooth(0.0, 0.10, Up) * (1.0 - Convoy::Smooth(1.6, 5.2, Up)));
			for (int32 J = 0; J < 3; ++J)
			{
				const double Way = 2.094 * J + 6.2832 * Convoy::Dice(Own, 2u), Off = (5.5 + 2.4 * Up) * Big;
				Brush.Lump(At + FVector(FMath::Cos(Way), FMath::Sin(Way), 0.0) * Off, (11.0 + 3.0 * Up) * Big, White, Lies, FMath::Min(0.95, 0.22 + 0.17 * Up), Own * 5u + static_cast<uint32>(J));
			}
			Shape::Splash(Up - 0.16, Own + 3u, bClose, Draws(At, 19.0 * Big, 1.0f));
		}
		// ---- The submarine, if she is blown up: white water round her, oil, and the destroyers' guns.
		const double Rose = Then - Strike.RisesAt;
		if (Strike.bOil && Rose > -1.0 && Rose < 16.0)
		{
			const FVector At = OnWater(Convoy::BoatAt(Strike, Then), 0.5);
			const double Lasts = Strike.bRises ? Convoy::RollLasts + 1.5 : 7.0;
			const double Boils0 = FMath::Min(1.0, Convoy::Smooth(-0.8, 0.4, Rose) * (1.0 - (Strike.bRises ? 0.45 : 1.0) * Convoy::Smooth(3.0, Strike.bRises ? 5.5 : Lasts, Rose)) * (Strike.bRises ? 1.0 - Convoy::Smooth(Convoy::RollLasts + 0.4, Convoy::RollLasts + 2.6, Rose) : 1.0) + (Strike.bRises ? Convoy::Smooth(Convoy::RollLasts - 3.2, Convoy::RollLasts - 1.4, Rose) * (1.0 - Convoy::Smooth(Convoy::RollLasts, Convoy::RollLasts + 2.4, Rose)) : 0.0));
			Brush.Shade(At, (13.0 + 1.9 * FMath::Max(Rose, 0.0)) * M, 0.50f * Left * static_cast<float>(Convoy::Smooth(0.0, 2.0, Rose) * (1.0 - Convoy::Smooth(10.0, 16.0, Rose))));
			const FVector Line = FrontOf(Strike.BoatHeads), Beam(-Line.Y, Line.X, 0.0);
			if (Strike.bRises)
			{
				// (her bows burst out of it; and where she goes down again the air comes up out of her)
				for (int32 J = 0; J < 4; ++J)
				{
					const double Since = Rose - (J == 0 ? 0.0 : J == 1 ? 0.35 : J == 2 ? 1.75 : Convoy::RollLasts - 1.2);
					if (Since < 0.0 || Since > Shape::SplashLasts) { continue; }
					const FVector Where = At + (Line * (J == 0 ? 20.0 : J == 1 ? 5.0 : J == 2 ? 26.0 : 0.0) + Beam * (J == 1 ? -8.0 : 0.0)) * M;
					Brush.NewHeap(Where);
					Shape::Splash(Since, Sail.Own * 59u + static_cast<uint32>(J), bClose, Draws(Where, (J == 0 ? 15.0 : J == 2 ? 12.0 : 10.0) * M, 1.0f));
				}
			}
			if (Boils0 > 0.02)
			{
				Brush.NewHeap(At);
				for (int32 J = 0; J < 3; ++J)
				{
					const double Way = 2.094 * J + 1.0;
					Brush.Lump(At + (Line * (17.0 * FMath::Cos(Way)) + Beam * (7.0 * FMath::Sin(Way))) * M, (Strike.bRises ? 19.0 : 13.0) * M, White, 0.50f * Left * static_cast<float>(Boils0), 0.42, Sail.Own * 5u + static_cast<uint32>(J));
				}
				const int32 Many = bClose ? 20 : 8;
				for (int32 J = 0; J < Many; ++J)
				{
					const uint32 Dice = Sail.Own * 71u + static_cast<uint32>(J);
					const double Boils = FMath::Frac(0.7 * Time + Convoy::Dice(Dice, 1u)), Hand = J % 2 == 0 ? 1.0 : -1.0;
					const FVector Where = At + (Line * ((Convoy::Dice(Dice, 5u) - 0.5) * (Strike.bRises ? 74.0 : 24.0)) + Beam * (Hand * (3.5 + 8.0 * Convoy::Dice(Dice, 2u)))) * M;
					Brush.Lump(Where, 7.5 * (0.6 + 0.8 * Boils) * M, White, 0.95f * Left * static_cast<float>(Boils0 * FMath::Min(1.0, 4.0 * Boils) * FMath::Pow(1.0 - Boils, 0.6)), 0.12 + 0.6 * Boils, Dice);
				}
			}
			for (size_t K = 0; K < Strike.Rounds.size(); ++K)
			{
				const Convoy::FRound& Round = Strike.Rounds[K];
				const double Gone = Then - Round.Fires, Lands = Then - Round.Lands;
				if (Gone < 0.0 || Lands > Shape::SplashLasts) { continue; }
				const uint32 Dice = Sail.Own * 97u + static_cast<uint32>(K);
				const FVector Gun = OnWater(Round.From, 8.0), Mark = OnWater(Round.At, 1.0), Way = (Mark - Gun).GetSafeNormal();
				if (Gone < 0.2)
				{
					const float Bright = Left * static_cast<float>(1.0 - FMath::Square(Gone / 0.2));
					Brush.Flash(Gun + Way * (9.0 * M), Way, 11.0 * M, 4.2 * M, FLinearColor(1.0f, 0.68f, 0.30f), 0.9f * Bright);
					Brush.Light(Gun, 17.0 * M, FLinearColor(1.0f, 0.52f, 0.20f), 0.24f * Bright);
				}
				if (Gone < 2.4)
				{
					Brush.NewHeap(Gun);
					Brush.Lump(Gun + (Way * (8.0 + 9.0 * (1.0 - FMath::Exp(-3.0 * Gone))) + Brush.Downwind * (6.0 * Gone)) * M, (4.0 + 3.6 * FMath::Sqrt(Gone)) * M, FLinearColor(0.50f, 0.45f, 0.385f), 0.75f * Left * static_cast<float>(FMath::Pow(1.0 - Gone / 2.4, 1.5)), FMath::Min(0.15 + 0.3 * Gone, 1.0), Dice);
				}
				if (Lands < 0.0) { continue; }
				Brush.NewHeap(Mark);
				if (Round.bHits) { Shape::Burst(Lands, Dice, bClose ? 1.0 : 0.0, Draws(Mark + FVector(0.0, 0.0, 2.0 * M), 5.0 * M, 1.0f)); }
				else { Shape::Splash(Lands, Dice, bClose, Draws(Mark, 5.5 * M, 1.0f)); }
			}
		}
	}
}
