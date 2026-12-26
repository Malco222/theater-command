#pragma once

#include "CoreMinimal.h"
#include "Campaign/MapConvoy.h"
#include "UObject/WeakObjectPtrTemplates.h"

class UProceduralMeshComponent;

/** A wake: how it reads the foam's picture as it was laid, and its paints. */
struct FConvoyFoam
{
	TWeakObjectPtr<UProceduralMeshComponent> Mesh;
	TArray<FVector> Points; // (a mesh takes no new colours without its points)
	TArray<FVector2D> Reads;
	TArray<FColor> Inks;
	TArray<float> Beams;   // (of torn foam only: it is carried astern by her beams as she runs)
	double Ran = 0.0, Shown = -1.0; // metres run; and how strongly it is painted now
};

/** A convoy that is there to be seen. */
struct FConvoySail
{
	int32 Lane = 0, Stretch = 0, Nth = 0;
	uint32 Own = 0;
	TheaterMapConvoy::FConvoy Form;
	TArray<TArray<FVector>> Funnels; // each merchantman's, metres, her bows toward -X; the escorts' after them
	double Began = 0.0;     // the world's second when its middle was at the stretch's beginning
	double From = 0.0, To = 0.0;
	FVector2D Slides = FVector2D::ZeroVector; // so far it still is from its way, which was bent round a fleet: it goes over by and by
	double SlidesSince = 0.0;
	int32 Made = 0, Parts = 0; // its meshes, made one a frame
	float Shown = 0.0f;     // how much of it stands: it rises from the water and sinks into it where it comes and goes
	bool bWanted = false, bFouled = false; // near the eye; a fleet is passing through it
	double Watched = 0.0;   // seconds it has been looked at from near by
	bool bThought = false;  // whether it will be attacked has been thrown for
	int32 Tries = 0;        // how often an attack on it found no room
	// An attack on it: laid out as it begins, on the way as it was then.
	TheaterMapConvoy::FStrike Strike;
	std::vector<TheaterMapConvoy::FSpot> Line; // the way it sails: its lane's, or as it was when the attack began
	double StruckAt = -1.0; // the world's second when the attack began
	double Heard = -1.0;
	TWeakObjectPtr<UProceduralMeshComponent> Body, Marked, Boat;
	TArray<TWeakObjectPtr<UProceduralMeshComponent>> Guards;
	FConvoyFoam Wake, MarkedWake;
	TArray<FConvoyFoam> GuardWakes;

	/** How far along its way its middle is, where that is, and how it heads. */
	double Along(double Time) const { return FMath::Clamp(From + (Time - Began) * TheaterMapConvoy::Pace, From, To + 60.0); }
	TheaterMapConvoy::FLies Middle(double Time) const;
	/** A ship of it: a merchantman, or past those an escort. */
	TheaterMapConvoy::FLies Ship(int32 Which, double Time) const;
	TheaterMapConvoy::FWreck Wreck(double Time) const { return TheaterMapConvoy::Wrecked(Strike, Time - StruckAt); }
	bool IsStruck(double Time) const { return StruckAt >= 0.0 && Strike.bLaid && Time - StruckAt >= Strike.HitAt; }
	bool IsLost(double Time) const { return IsStruck(Time) && Time - StruckAt >= Strike.UnderAt; }
};

/**
 * (Release 2, tc.Map.TrueConvoys.) What the campaign map keeps of the convoys on its sea lanes: each lane's way (MapConvoy.h, plain
 * numbers) and the convoys that are near the eye, with their ships. CampaignConvoys.cpp makes, moves and draws them.
 */
struct FTheaterConvoys
{
	struct FLane
	{
		TArray<FVector2D> Path;
		bool bRaided = false;
		double Flow = 1.0;
		uint32 Seed = 1;
		bool bLaid = false;
		double Early = 0.0;   // so many seconds its convoys are ahead of the clock: for a picture one is wherever one looks (tc.Map.ConvoyStrikes 2)
		TheaterMapConvoy::FWay Way;
		FString Guards, Boats; // whose destroyers sail with its convoys, and whose submarines hunt them
	};
	TArray<FLane> Lanes;
	FString Key;               // what they were laid from

	TArray<TSharedPtr<FConvoySail>> Sails;

	TArray<FVector> Lying;     // the fleets on the water as they were last looked at: map X and Y, and how much of it each covers
	double LookedAt = -10.0;   // and when that was
	double LastStrike = -1000.0;
	double Ticked = 0.0;       // the clock as they were last moved
	int32 Strikes = 0, Frames = 0;
	bool bWarm = false;        // whether all their ships' models are made
};
