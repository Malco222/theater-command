#pragma once

#include "CoreMinimal.h"
#include "Campaign/CampaignView.h"
#include "Campaign/MapFight.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AArmyPiece;
class UProceduralMeshComponent;

/**
 * (Release 2, tc.Map.TrueFight; Brian, 23 December 2026: "i want this to look like a 3d movie production".) What the
 * campaign map keeps of an attack that is fought before the player's eyes: who goes where (MapFight.h, plain numbers), the
 * ground it is fought on and its figures, each a still model of its own that is moved. CampaignFights.cpp stages and
 * draws it.
 */

/** What the map is told of an attack whose result is known and is now to be seen. */
struct FMapFightAsk
{
	int32 Region = INDEX_NONE;             // where it was fought
	TArray<int32> Corps;                   // the player's corps that went in: they go from where their pieces stand
	TArray<int32> Onward;                  // those of them that stand in it afterwards: the ground is theirs, or they lie before its town
	TArray<FBattleUnit> Attackers, Defenders;
	bool bWon = false;
	bool bYielded = false;                 // the defenders fell back without a fight
	bool bTown = false;                    // it is the town that is gone at, not an army in the field
	double Loss = 0.0, TheirLoss = 0.0;    // the share of its men each side lost
	// ---- (another country's attack on the player, in the watch of the others' month: StageAttackOn)
	int32 From = INDEX_NONE;               // they set out from this province even where no army of theirs was seen in it
	double Skips = 0.0;                    // so many seconds of it are over as it is first seen, the eye on its way to it
	bool bLanding = false;                 // they come from over the sea (StageLanding)
};

/** The troops of an army as they stand round their flag, lent by CampaignTrueArmies.cpp. */
struct FTroopsLent
{
	TheaterMapArmies::FArmy Army;
	FString Tag;
	bool bOnSnow = false;
	bool bWhole = true; // all of its corps go
	double Metre = 9.0, Most = 1.0, Bearing = 0.0;
	uint32 Seed = 1;
};

/** One attack that is being seen, or one place under a barrage. */
struct FTheaterFight
{
	TheaterMapFight::FPlan Plan;
	int32 Region = INDEX_NONE;
	uint32 Seed = 1;
	double Asked = 0.0;    // the world's seconds as it was staged
	double Began = 0.0;    // and as its first gun fires
	double Skips = 0.0;    // so far on it is as it is first seen
	double Heard = -1.0, LastBang = -9.0, LastShot = -9.0, LastSalvo = -9.0; // how far it has been heard, and when the last shell, the last gun and the destroyer's last salvo were
	double Joint = 1.0;    // how much larger than life both sides are ever drawn while they fight
	bool bReady = false;   // every figure is made, and the clock runs
	bool bTold = false;    // the map has been shown its result
	bool bHomeAgain = false; // those who went back are home, and stand round their flags again
	FVector Middle = FVector::ZeroVector; // of the ground it is fought for
	double Wide = 0.0;     // and how far across that is

	/** One army that goes forward: its way over the ground, and the piece it belongs to. */
	struct FColumn
	{
		TheaterMapArmies::FRoad Road; // from its flag to the defenders'
		TWeakObjectPtr<AArmyPiece> Piece;
		TArray<int32> Corps;
		FString Tag;
		bool bOnSnow = false, bWhole = true;
		bool bOut = false;     // its troops have been put away while they fight
		bool bLies = false;    // it has not got into the town, and lies before it: the map marches it to its place there
		double LeftAt = 1e9;   // when it became the map's own again: it marches on, or has been sent elsewhere
		double Metre = 9.0, Most = 1.0, Bearing = 0.0;
		FVector Foot = FVector::ZeroVector;
	};
	TArray<FColumn> Columns;
	TArray<int32> Fresh;       // corps of theirs nobody had seen before they came at him, until the map has been asked where they went
	// Those who are attacked: where they stand, the way they look, and the piece they belong to where one is seen.
	TWeakObjectPtr<AArmyPiece> Theirs;
	TWeakObjectPtr<AArmyPiece> Inland; // (a landing) their army where it stands too far from the beach for its own men to be those who hold it
	TArray<int32> TheirCorps;   // the corps of that piece, once they are beaten and until the map has been asked where they went
	double TheyLeftAt = 1e9;    // when those of them who are left became the map's own again, on their way back
	FString TheirTag;
	bool bTheirSnow = false;
	double TheirMetre = 9.0, TheirMost = 1.0, TheirBearing = 0.0;
	FVector Stand = FVector::ZeroVector;

	struct FBody
	{
		TWeakObjectPtr<UProceduralMeshComponent> Mesh; // (the map's own: it hangs on its root)
		FVector At = FVector::ZeroVector, Front = FVector::ForwardVector, Up = FVector::UpVector; // where it is now, in the turn of the world it was staged in
		double Metre = 9.0, Pace = 0.0;
		double SweptAt = 1e9;  // when it is cleared away for those who come to stand there, if it is
		bool bShown = false, bBurnt = false;
		FVector Struck = FVector::ZeroVector; // where it was hit, on the ground
		bool bStruck = false;  // it was seen being hit: the smoke of that stands there when it is gone itself
	};
	TArray<FBody> Bodies; // one for each of the plan's figures

	/** A landing craft: its hull, with its bow at the water's edge of its own model, and its ramp, hinged there. */
	struct FCraft
	{
		TWeakObjectPtr<UProceduralMeshComponent> Hull, Ramp;
		FVector At = FVector::ZeroVector, Front = FVector::ForwardVector; // its bow on the water, and the way it points
		double Metre = 9.0, Pace = 0.0, Sea = 0.0, X = 0.0; // (Sea: how high the water stands there; X: how far along the way its bow is)
		bool bShown = false;
	};
	TArray<FCraft> Boats; // one for each of the plan's boats
	int32 BoatsMade = 0;

	/** The destroyer off the beach (the plan's Escort), her guns turned to it. Of her own model: her bows toward -X, her right hand at -Y, metres. */
	struct FShip
	{
		TWeakObjectPtr<UProceduralMeshComponent> Mesh, Wake;
		TArray<FVector2D> Foam; // how her wake reads the foam's picture as it was laid (torn foam only)
		TArray<FVector> FoamPoints; // (a mesh takes no new reading without its points)
		FString Nation;
		TArray<FVector> Funnels, Muzzles;
		TArray<double> Lags;   // each muzzle's turret fires so long after the first of its salvo
		TArray<bool> Astern;   // and is one of those abaft her bridge: these and the others fire by turns
		double Scale = 0.3, Long = 115.0, Beam = 11.0; // (Scale: a metre of hers in the army's)
		double Metre = 0.0, Sea = 0.0; // the army's metre as she is drawn now; and how high the water stands there
		bool bMade = false, bShown = false;
	};
	FShip Ship;
	bool bAshoreHeard = false;

	/** One of the tanks' shots, once it is fired: smoke stands where it was made, whoever made it drives on or is the map's own again. */
	struct FFired
	{
		FVector Muzzle = FVector::ZeroVector, Front = FVector::ForwardVector; // as it was fired
		FVector Mark = FVector::ZeroVector; // where it strikes; until then it follows what it is fired at
		double Metre = 9.0, MarkMetre = 9.0;
		bool bFired = false, bStruck = false;
	};
	TArray<FFired> Fired; // one for each of the plan's shots

	/** What an army leaves standing where it was while it fights: its tents, crates and lorry. */
	struct FLeft
	{
		TWeakObjectPtr<UProceduralMeshComponent> Mesh;
		int32 Column = INDEX_NONE; // or none: the defenders'
		FVector Foot = FVector::ZeroVector;
		double Most = 1.0;
		struct FHeap
		{
			FVector At = FVector::ZeroVector;
			double Wide = 0.0;
		};
		TArray<FHeap> Heaps; // where its lorry, its stores and its tents are, from its foot at their life size
		double GoneAt = 1e9;   // when it is given up, if those who left it do not come back
	};
	TArray<FLeft> LeftBehind;
	TArray<double> PutOutAt; // and for each of its shells, when the fire it lit is put out for the same reason
	bool bSwept = false;     // that has been looked at
	int32 Made = 0;
};
