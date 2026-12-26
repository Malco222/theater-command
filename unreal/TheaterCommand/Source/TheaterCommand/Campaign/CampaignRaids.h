#pragma once

#include "CoreMinimal.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/MapRaid.h"
#include "Templates/Function.h"

class UProceduralMeshComponent;

/**
 * (Release 2, tc.Map.TrueRaid; Brian, 23 December 2026: "i want this to look like a 3d movie production".) What the
 * campaign map keeps of a raid that is flown as a war film shows it: how it is flown (MapRaid.h, plain numbers) and its
 * machines, each a still model of its own that is moved and never made again. CampaignRaids.cpp flies and draws it.
 */
struct FTrueRaid
{
	TheaterMapRaid::FPlan Plan;
	bool bBombers = true, bNight = false;
	bool bLeads = true; // (the first group of its raid: it brings the flares, and the light guns fire at it)
	uint32 Seed = 1;
	double Wings = 0.0;  // a wingspan of these bombers as they are drawn, in the world's units
	double Leg = 0.0;    // the way to the target as it was planned, in the world's units
	int32 Fires = 8; // how many of its bombs may light one
	int32 Guards = 0, Rivals = 0; // how many fighters go with them, and how many come up to meet them
	int32 MeetField = INDEX_NONE; // the province whose airfield those take off from and land on (nothing: open ground, or they come from far off)
	double Wheels = 0.0; // how high on the table one of them stands there on its wheels
	// (the raid's own frame on the table, in this frame: its airfield, the way to the target, the way across it, and how far the target's ground stands over the field's)
	FVector Field = FVector::ZeroVector, Course = FVector::ForwardVector, Abeam = FVector::RightVector;
	double Rises = 0.0, Stretch = 1.0;

	/** One kind of machine, read once for the raid. */
	struct FKind
	{
		FString Name;
		double Metre = 0.0;
		bool bRead = false;
		FMiniatureMesh Model;
	};
	FKind Bomber, Guard, Rival;
	struct FMachine
	{
		TObjectPtr<UProceduralMeshComponent> Mesh;
		FVector At = FVector::ZeroVector, Ahead = FVector::ForwardVector;
		double Size = 0.0; // half its wingspan, as it is drawn now
		double Aloft = 1.0; // how far it has climbed from its field, where it has one (0 on its wheels)
		bool bShown = false;
	};
	FMachine Bombers[TheaterMapRaid::MostPlanes], GuardAt[TheaterMapRaid::Guards], RivalAt[TheaterMapRaid::Rivals];
	/** A bomber's own shape as a thin skin of light, worn by the one a searchlight holds. */
	TObjectPtr<UProceduralMeshComponent> Shell;

	/** Where each bomb strikes, and whether the sea is there or a fire takes hold. */
	struct FStruck
	{
		FVector At = FVector::ZeroVector;
		bool bSea = false, bFire = false;
	};
	FStruck Struck[TheaterMapRaid::MostBombs], Crashed[TheaterMapRaid::MostDown];
	double StruckFrom = -1.0; // (the turn of the world and the place these were last worked out for)
	// A burst of flak close by jolts the bomber it is nearest to: which, when, and how far over it rolls (radians).
	int32 JoltOf = INDEX_NONE;
	double JoltAt = -10.0, JoltRoll = 0.0;

	/** From the raid's own frame (map units, its airfield at nothing) to the world. */
	FVector Spot(const TheaterMapRaid::FSpot& L, double UnitScale) const
	{
		return Field + Course * (L.X * UnitScale * Stretch) + Abeam * (L.Y * UnitScale * Stretch) + FVector(0.0, 0.0, Rises * FMath::Clamp(L.X / FMath::Max(Plan.Leg, 1.0), 0.0, 1.0) + L.Z * UnitScale);
	}
	FVector Way(const TheaterMapRaid::FSpot& L) const { return Course * L.X + Abeam * L.Y + FVector(0.0, 0.0, L.Z); }
};

/** What UpdateSmoke lends the raids to draw with: its own puffs, billows and fires (CampaignMapActor.cpp). */
struct FRaidBrush
{
	TFunctionRef<void(const FVector&)> NewHeap;                                                        // all that follows rises from here
	TFunctionRef<void(const FVector&, double, const FLinearColor&, float, double, uint32)> Lump;       // a billow: place, radius, colour, thickness, how worn, its own dice
	TFunctionRef<void(const FVector&, double, double, double, int32, float)> Tongue;                   // a tongue of flame: place, half its breadth, half its height, turn, which, strength
	TFunctionRef<void(const FVector&, int32, double, float)> Blaze;                                    // a fire's flames: foot, seed, size, strength
	TFunctionRef<void(const FVector&, int32, double, const TheaterMapSmoke::FPlume&, float, double, float)> Fume; // and its smoke: mouth, seed, size, kind, strength, how high it has come, how brightly its fire lights it from below
	TFunctionRef<void(const FVector&, double, const FLinearColor&, float)> Light;                      // a soft round light
	TFunctionRef<void(const FVector&, double, float)> Shade;                                           // a soft shadow lying on the ground
	TFunctionRef<void(const FVector&, const FVector&, double, double, const FLinearColor&, float)> Streak; // a thing drawn out along a line
	TFunctionRef<void(const FVector&, const FVector&, double, double, const FLinearColor&, float)> Flash;  // and a light drawn out along one, as bright by night as by day
	double Now = 0.0, Distance = 0.0;
	FVector Focus = FVector::ZeroVector, Downwind = FVector::RightVector, Sun = FVector(0.0, 0.0, -1.0); // (Sun: the way its light goes)
	FVector Right = FVector::RightVector, Up = FVector::UpVector, Eye = FVector::ZeroVector; // (the screen's, in the world, and the eye)
	float Moon = 0.0f;
};
