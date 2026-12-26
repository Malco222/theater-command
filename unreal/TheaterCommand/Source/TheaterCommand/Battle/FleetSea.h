#pragma once

#include "CoreMinimal.h"
#include "Battle/FleetSeaCore.h"
#include "Battle/FleetWake.h"
#include "Tasks/Task.h"
#include "UObject/StrongObjectPtr.h"

#include <atomic>
#include <memory>

class AActor;
class UMaterialInstanceDynamic;
class USceneComponent;
class UTexture2D;
class UTheaterStillMesh;

/**
 * THE FLEET'S SEA (Brian, 23 December 2026: "lets make the water more real"): the engine's side of the sea battle's real
 * water, on the row "realsea" (-TheaterSeaRealWater=1). The waves are Battle/FleetSwell's, the wakes Battle/FleetWake's,
 * the light Battle/FleetSeaInk.inl's, all plain C++ that Tools/fleet_sea tests and draws in the cloud; this hands them to
 * the graphics chip each frame:
 *
 * - one sheet (a still mesh whose points hold only their column and row): the material M_FleetSea lays them out as a fan
 *   round the eye (FleetSwell::Fan) and lifts them with the waves, so the sheet itself is never made again;
 * - the four bands of waves, worked out on tasks between one frame and the next, each sent as two small pictures: the two
 *   broad bands every frame, the chop and the ripples by turns (BeginBands);
 * - the two wake windows, a fine one round what the camera looks at (thirty times a second close by, less often the more
 *   of the sea it shows and the longer it takes: FineEvery) and a broad one a few times a second, drawn on tasks beside the
 *   frame and sent when they are done, only as far as there is a wake in them. On a cut both are drawn before the frame
 *   shows. All else of them is background work, on one hand each: the frame's own tasks go first. And of the fine one only
 *   the water by the ships is drawn each time, over pictures of the long wakes astern that are kept for up to half a second
 *   (FleetWake::Rota): counted off the Mac, some six tenths of the work, and a third where ships crowd together.
 *
 * Without M_FleetSea (Tools/build_content.py makes it) Begin says so and gives false, and the scene keeps its old sea.
 * Places are the board's: metres, X east, Y north, Z up from the still sea; the world's X is the board's Y and its Y the
 * board's X (ASeaBattle::World).
 */
class FFleetSeaSheet
{
public:
	/** What the scene lends it. */
	struct FRoom
	{
		AActor* Owner = nullptr;
		USceneComponent* Root = nullptr;
		double UnitsPerMetre = 100.0;
		FVector2D Middle = FVector2D::ZeroVector; // the board's middle (metres)
		double Wind = 8.0;                        // metres a second
		double Toward = 0.0;                      // the way it blows, radians from east toward north
		uint64 Seed = 1;
		FLinearColor Sky = FLinearColor::White;   // the sky's light over the horizon
		FVector SkyOver = FVector(0.17, 0.20, 0.23); // and higher up, as shares of it (red, green, blue): a clear day's
		double SkyFalls = 0.105;                  // how fast it falls off to that (radians up)
		FVector Sun = FVector::UpVector;          // the way to the key body, in the world's axes
		double SunShare = 1.0;                    // its strength against a clear day's
		double LeastSwell = 0.0, SwellLong = 0.0; // the swell raised to this height and length (FleetSwell::Weather; 0: as the wind has it)
	};
	/** Where the camera is this frame. */
	struct FEye
	{
		FVector At = FVector::ZeroVector; // world units
		FRotator Facing = FRotator::ZeroRotator;
		double LensDegrees = 50.0;        // across the picture
		double HighOverWide = 0.625;      // the picture's shape
		double Subject = 0.0;             // how far off what it looks at stands (metres; 0: where its middle meets the sea)
		bool bCut = false;
	};
	/** A fire on or over the water, which the waves mirror with its smoke: its foot on the board (metres), how high its
	 * flames stand, the two half axes of the oval they stand on, and how bright it is (0 to 1). */
	using FFire = FleetSea::Fire;
	using FHull = FleetSea::Hull;

	FFleetSeaSheet() = default;
	~FFleetSeaSheet();
	FFleetSeaSheet(const FFleetSeaSheet&) = delete;
	FFleetSeaSheet& operator=(const FFleetSeaSheet&) = delete;

	/** Works the sea out from its wind (some 40 ms, once a battle) and lays the sheet. False, with a line in the log, when it cannot. */
	bool Begin(const FRoom& In);
	bool IsOn() const { return bOn; }
	/** Drawn now (false while the eye is under the water, when the old sheet's underside shows). */
	bool IsShown() const { return bShown; }

	/** Whether a wake picture is begun this frame, so that the scene fills Scene first (the ships as they are now). */
	bool WantsScene(double RealNow, bool bCut) const;
	FleetWake::Scene& Scene()
	{
		bLaid = true;
		return Laying;
	}
	/** The fires the water mirrors: the brightest four by the eye are kept. */
	void SetFires(const TArray<FFire>& Given) { Fires = Given; }
	/** The ships it mirrors: the four that look the largest from the eye are kept. */
	void SetHulls(const TArray<FHull>& Given) { Hulls = Given; }

	/** After the eye is aimed. bHide: the sea is not drawn (the eye is under it). */
	void Tick(double BattleT, double RealNow, const FEye& Eye, bool bHide);

	/** How high the water stands at a place of the board (metres over the still sea), as drawn: the waves longer than Least
	 * metres, and the ships' bow waves and wakes where the fine picture of them lies. 0 when it is off. */
	double HeightAt(double X, double Y, double Least = 0.0) const;
	/** Of that the waves alone, without what the ships do to the water: what a ship rides (Battle/HullSeaScene). Quicker than
	 * HeightAt, and right to a hand's breadth. */
	double WavesAt(double X, double Y, double Least) const;
	/** The height from trough to crest of the highest third of the waves (metres). */
	double Significant() const { return bOn ? Swell.Significant() : 0.0; }

	/** The sheet's own middle laid elsewhere on the board (metres): a convoy steams a hundred kilometres in a night, and the chip
	 * counts from here in single numbers, too coarse that far off. Only at a cut. */
	void MoveTo(const FVector2D& Middle);

	/** What it cost, for the log. */
	void SayTimes();
	void End();

private:
	/** A picture's levels as the renderer takes them. */
	struct FLevels
	{
		FUpdateTextureRegion2D Of[12];
		int32 Many = 0;
		FLevels(int32 Side, int32 InMany);
		/** Only the points from First to Last (west and south, east and north) of a picture Side a side. */
		void Take(int32 Side, const int32 (&First)[2], const int32 (&Last)[2]);
	};
	/** One band of the waves at one moment. Reading: how many of its pictures the renderer still reads. */
	struct FMoment
	{
		FleetSwell::Sheet Of;
		FLevels Levels{ FleetSwell::N, FleetSwell::Levels };
		std::atomic<int32> Reading{ 0 };
	};
	/** A band: its two pictures on the chip, its last few moments, and the one being worked out. */
	struct FBand
	{
		TStrongObjectPtr<UTexture2D> Place, Lean;
		std::shared_ptr<FMoment> Moments[4];
		int32 Now = INDEX_NONE, Making = INDEX_NONE;
		UE::Tasks::TTask<double> Work; // (the milliseconds it took)
	};
	/** One drawing of a wake window. */
	struct FHand
	{
		FleetWake::Window Drawn;
		FLevels Levels;
		std::atomic<int32> Reading{ 0 };
		explicit FHand(int32 Side) : Drawn(Side), Levels(Side, Drawn.Levels()) {}
	};
	/** A wake window: its two pictures on the chip, and two drawings, the one shown and the one being drawn. */
	struct FPane
	{
		TStrongObjectPtr<UTexture2D> Marks, Shapes;
		std::shared_ptr<FHand> Hands[2];
		std::shared_ptr<FleetWake::Scene> Of;
		FleetSea::Window Shown, Next;
		int32 Showing = 0;
		int32 First[2] = { 0, 0 }, Last[2] = { -1, -1 }; // the part of the chip's two pictures that holds the drawing sent last
		bool bDrawing = false, bEver = false;
		double BegunAt = -1.0e9;
		UE::Tasks::TTask<double> Work; // (the milliseconds it took)
		double Total = 0.0, Longest = 0.0;
		int32 Count = 0;
		int32 Over = 0;      // (how many of them were drawn over kept pictures)
		double Took = 0.015, Late = 0.03; // what one takes nowadays, and how long after it was asked for it shows (seconds)
		double AskedAt = 0.0;
	};
	/** The kept pictures of the wakes astern, for the fine window. */
	struct FKeeping
	{
		std::unique_ptr<FleetWake::Rota> Turns;
		std::shared_ptr<FleetWake::Rota::Job> Making;
		UE::Tasks::TTask<double> Work; // (the milliseconds it took)
		bool bDue = false;             // (one is to be begun in the next frame, which needs the scene for it)
		FleetSea::Window Last;         // the window asked for in the last frame, and how it moves (metres a second)
		double MoveX = 0.0, MoveY = 0.0;
		double Total = 0.0, Longest = 0.0;
		int32 Count = 0;
	};

	bool bOn = false, bShown = false;
	FRoom Room;
	FleetSwell::Field Swell;
	FleetSea::Numbers Nums, Sent; // (the frame's, and what the material was last told)
	TStrongObjectPtr<UMaterialInstanceDynamic> Ink;
	TWeakObjectPtr<UTheaterStillMesh> Sheet;
	TStrongObjectPtr<UTexture2D> Lace;
	FBand Bands[FleetSwell::Bands];
	uint32 Beat = 0; // (counts the frames, for the two finer bands' turns)
	double SeaT = 0.0, LastBattleT = 0.0, LastRealT = -1.0, Rate = 1.0, Step = 1.0 / 60.0;
	FPane Fine, Broad;
	FKeeping Keeping;
	FleetWake::Scene Laying;
	bool bLaid = false; // (Laying is this frame's)
	TArray<FFire> Fires;
	TArray<FHull> Hulls;
	double BandTotal = 0.0, BandLongest = 0.0, TickTotal = 0.0, TickLongest = 0.0;
	int32 BandCount = 0, TickCount = 0;

	double FineEvery() const;
	/** bAll: every band for T itself. Else the two finer ones by turns, one a frame, each for the middle of the two it is shown. */
	void BeginBands(double T, double Lead, bool bAll);
	void EndBands();
	/** bNow: the frame waits for it. */
	void BeginPane(FPane& Pane, const FleetSea::Window& Where, double Lead, bool bNow);
	void EndPane(FPane& Pane);
	void TickKeeping(const FleetSea::Window& Want, double Real, bool bCut);
	void LayFires(double EyeX, double EyeY);
};
