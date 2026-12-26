// A strike on a harbour that is no set piece (release 2, the row "flyShips"; AIR-SCENE.md item 219): the country round its
// water. Its water and ships are AAirStage's ("harbour"), its bay and what stands round it the rules' own
// (src/battle/air/harbours.ts), its country the board's, painted as under any raid (Battle/AirLand) and cut along the shore
// here (Battle/AirShore), since the painted sea has no waves and no ships on it.
//  - LayHarbour: in LayGround's place of the flat sea and the plain rings of land: the plain land, cut along the coast,
//    under the pictures; and the shore round the bay, a quay's wall or a beach that runs down into the water.
//  - CutToCoast: a picture's sheet, for LayLand and TownStep.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirGround.h"
#include "Battle/AirShore.h"
#include "Battle/AirStage.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

bool AAirBattle::OnHarbour() const
{
	return State.IsValid() && State->Board.StageKey == "harbour" && Stage && Stage->IsRaised();
}

void AAirBattle::CutToCoast(const AirShore::Box& Whole, const AirShore::Box* Hole, double Cell, double High, TArray<FVector>& Points, TArray<int32>& Triangles, TArray<FVector2D>& Uv) const
{
	FAirBattleState& S = *State;
	if (!S.Coast)
	{
		S.Coast = std::make_shared<const AirShore::Land>(S.Board.Land);
	}
	const AirShore::Sheet Cut = S.Coast->Lay(Whole, Hole, Cell);
	const int32 First = Points.Num();
	for (const AirShore::Pt& At : Cut.At)
	{
		Points.Add(World(At.first, At.second, High));
		Uv.Add(FVector2D((At.first - Whole.X0) / (Whole.X1 - Whole.X0), (Whole.Y1 - At.second) / (Whole.Y1 - Whole.Y0)));
	}
	for (size_t K = 0; K + 2 < Cut.Tris.size(); K += 3)
	{
		// (the way round that faces up, as FMiniatureMesh lays them)
		const int32 A = First + Cut.Tris[K], B = First + Cut.Tris[K + 1], C = First + Cut.Tris[K + 2];
		const FVector Facing = (Points[B] - Points[C]) ^ (Points[A] - Points[C]);
		Triangles.Append(Facing.Z >= 0.0 ? TArray<int32>{ A, B, C } : TArray<int32>{ A, C, B });
	}
}

void AAirBattle::LayHarbour(const FColor& Plain, const FColor& Dry, const FColor& Wet)
{
	// (metres: how far the plain land reaches each way, as the stage's sea does; how far under the pictures it lies; the
	// shore's top, level with the target seen close (TownOver), its breadth on the level, and how deep it runs)
	constexpr double Far = 200000.0, Under = 0.6, Top = AirGround::BoardLand::LandHigh + 0.6, Beach = 9.0, Deep = 1.2, Round = 40000.0;
	FAirBattleState& S = *State;
	auto Mesh = [this](const TCHAR* Name, const TArray<FVector>& Points, const TArray<int32>& Triangles, const TArray<FVector>& Normals, const TArray<FColor>& Colours)
	{
		UProceduralMeshComponent* Made = NewObject<UProceduralMeshComponent>(this, Name);
		Made->SetupAttachment(Root);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCastShadow(false);
		Made->RegisterComponent();
		Made->CreateMeshSection(0, Points, Triangles, Normals, TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), false);
		Made->SetMaterial(0, PlainInk);
		Ground.Add(Made);
	};
	const double AimX = S.Board.TargetX, AimY = S.Board.TargetY;
	{
		TArray<FVector> Points, Normals;
		TArray<int32> Triangles;
		TArray<FVector2D> Uv;
		TArray<FColor> Colours;
		CutToCoast({ AimX - Far, AimY - Far, AimX + Far, AimY + Far }, nullptr, 20000.0, AirGround::BoardLand::LandHigh - Under, Points, Triangles, Uv);
		Normals.Init(FVector::UpVector, Points.Num());
		Colours.Init(Plain, Points.Num());
		Mesh(TEXT("AirHarbourLand"), Points, Triangles, Normals, Colours);
	}
	// (each stretch of it two faces: dry, then wet and darker down into the water; a quay's wall stained at its foot)
	const AirShore::Edge Shore = S.Coast->Shore(AimX, AimY, Round, Beach, S.Board.Port.Quay, 6.0);
	const FColor Wall(126, 124, 116), Weed(58, 60, 52);
	TArray<FVector> Points, Normals;
	TArray<int32> Triangles;
	TArray<FColor> Colours;
	for (size_t K = 0; K < Shore.Top.size(); ++K)
	{
		const bool bWall = Shore.bQuay[K] != 0;
		const AirShore::Pt &Up = Shore.Top[K], &Down = Shore.Foot[K], &Away = Shore.Away[K];
		// (the middle row at the water's reach, half a metre over it)
		const double Share = (Top - 0.5) / (Top + Deep);
		const FVector Out = WorldVector(Away.first, Away.second, 0.0).GetSafeNormal();
		const FVector Faces = bWall ? Out : (Out * (Top + Deep) + FVector::UpVector * Beach).GetSafeNormal();
		for (const double At : { 0.0, Share, 1.0 })
		{
			Points.Add(World(FMath::Lerp(Up.first, Down.first, At), FMath::Lerp(Up.second, Down.second, At), FMath::Lerp(Top, -Deep, At)));
			Normals.Add(Faces);
			Colours.Add(bWall ? (At > 0.0 ? Weed : Wall) : At > 0.0 ? Wet : Dry);
		}
		if (!Shore.bJoined[K])
		{
			continue;
		}
		for (int32 Row = 0; Row < 2; ++Row)
		{
			const int32 A = static_cast<int32>(K) * 3 + Row;
			// (both ways round: a wall seen along its own length from landward has no back to see through)
			Triangles.Append({ A, A + 1, A + 4, A, A + 4, A + 3, A, A + 4, A + 1, A, A + 3, A + 4 });
		}
	}
	const int32 Rows = static_cast<int32>(Shore.Top.size());
	if (Rows > 0)
	{
		Mesh(TEXT("AirHarbourShore"), Points, Triangles, Normals, Colours);
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: %s: %d breakwaters, piers, sheds and cranes, %d oil tanks, %d stretches of shore round the bay."),
		S.Board.Port.Port.empty() ? TEXT("the harbour") : UTF8_TO_TCHAR(S.Board.Port.Port.c_str()), static_cast<int32>(S.Board.Port.Yard.size()), static_cast<int32>(S.Board.Port.Tanks.size()), Rows / 2);
}
