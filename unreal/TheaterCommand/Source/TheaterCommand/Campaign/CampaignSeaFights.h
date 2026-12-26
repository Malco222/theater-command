#pragma once

#include "CoreMinimal.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignView.h"
#include "Campaign/MapSeaFight.h"
#include "UObject/WeakObjectPtrTemplates.h"

class UProceduralMeshComponent;

/**
 * (Release 2, tc.Map.TrueFightSea.) What the campaign map keeps of a battle at sea that is fought before the player's eyes: the
 * plan of it (MapSeaFight.h, plain numbers), where on the sea it lies, and its ships, each a model of its own that is moved.
 * CampaignSeaFights.cpp stages and draws it.
 */

/** What the map is told of a fleet's attack whose result is known and is now to be seen; its fleets still lie as they did before it. */
struct FMapSeaAsk
{
	int32 Own = INDEX_NONE, Target = INDEX_NONE; // the player's fleet that was sent in, and the one it was sent at
	int32 Zone = INDEX_NONE;                     // the sea it was fought in
	TArray<FSinking> Sinkings;                   // who went down in it
};

struct FTheaterSeaFight
{
	TheaterMapSeaFight::FPlan Plan;
	TheaterMapSeaFight::FRoom Room;
	uint32 Seed = 1;
	int32 Zone = INDEX_NONE;
	bool bTheyLie = false;  // they were at anchor
	double Asked = 0.0, Began = 0.0; // the world's seconds as it was staged, and as the turrets begin to come round
	bool bReady = false;    // every ship is made, and the clock runs
	bool bTold = false;     // the map has been shown its result
	double Heard = -1.0, LastGun = -9.0, LastBang = -9.0; // how far it has been heard, and when the last guns and the last blow were
	int32 GunsHeard = 0;
	double Metre = 0.9, Water = 0.0; // a metre of the ships' in the world, and how high the water stands there
	FVector Foot = FVector::ZeroVector, Ahead = FVector::ForwardVector, Across = FVector::RightVector; // where the plan's nought lies, the way both lines steer, and the way to the enemy's
	FVector Middle = FVector::ZeroVector; // of the water it is fought on
	double Wide = 0.0;      // and how far across that is

	struct FHull
	{
		FString Nation;
		TWeakObjectPtr<UProceduralMeshComponent> Hull, Guns, Wake;
		TSharedPtr<FMiniatureMesh::FTrueShip> Parts; // her turrets, barrels and muzzles (without her model)
		TSharedPtr<FMiniatureMesh> GunsLaid;    // her guns as she is built
		TArray<uint8> Which;                    // and which of the movers each point of them is of
		struct FTurret
		{
			uint8 Half = 0;                     // which of her half salvos she fires with
			double OutAt = 1e9;                 // it was struck then, and neither turns nor fires after it
		};
		TArray<FTurret> Turrets;                // one for each of the Parts'
		TArray<double> Bear, Raise;             // as they were last laid
		TArray<FVector> Funnels;
		double Scale = 1.0;                     // her own metres in the plan's
		TArray<FVector2D> Foam;                 // how her wake reads the foam's picture as it was laid
		TArray<FColor> FoamInks;
		TArray<FVector> FoamPoints; // (a mesh takes no new colours without its points)
		double Beam = 10.0, FoamLeft = 1.0;
		bool bThere = false;
	};
	TArray<FHull> Hulls; // one for each of the plan's ships
	int32 Made = 0;

	/** The fleets that fight: their pieces' ships are off the table meanwhile. The two whose colours fly over the lines, his and theirs. */
	TArray<int32> Fleets;
	TArray<int32> Returned; // and those that are themselves again
	int32 Flags[2] = { INDEX_NONE, INDEX_NONE };

	/** The smoke in which they change places: over each ship of the resting fleets and of the lines, as the battle opens and as they go home. */
	struct FBank
	{
		FVector Middle = FVector::ZeroVector, Along = FVector::ForwardVector; // on the water, in the chart's own turn of the world
		double Long = 100.0, From = 0.0; // how much of the water it covers, in the world; and when it begins to gather
		uint32 Own = 1;
	};
	TArray<FBank> Banks;
	bool bOpened = false, bHome = false; // the banks of either are laid

	/** Where one of its ships is, on the water, and how she lies. bRides: with the swell, her own guns and what strikes her. */
	TheaterMapSeaFight::FPose Lies(int32 Which, double Time, bool bRides, FVector& OutAt, FVector& OutFront, FVector& OutSide, FVector& OutUp) const;
	/** The way one of her turrets points, degrees to the right of her bows. False: it cannot be brought to bear, or is out of the battle. */
	bool Bears(int32 Which, int32 Turret, double Time, double& OutBears) const;
	FVector Place(double X, double Y) const { return Foot + (Ahead * X + Across * Y) * Metre; }
	static double RaisedAt(double Time);
};
