#pragma once

#include "CoreMinimal.h"
#include "Battle/ShipDecks.h"
#include "Battle/ShipFineCore.h"
#include "Battle/ShipGritCore.h"
#include "Battle/ShipGunMounts.h"
#include "Battle/ShipIce.h"
#include "Battle/ShipPaintCore.h"
#include "Components/MeshComponent.h"

#include <utility>
#include <vector>

#include "ShipFineMesh.generated.h"

class FShipFineShape;
struct FMiniatureMesh;

/** One of a finer ship's turrets, as Content/Models/Ships/Fine/<Name>.json gives it, in the game's own frame (her bow
 * toward -X, her right hand at -Y, metres). */
struct FShipFineTurret
{
	FString Name;                             // "turret.A"
	FVector Pivot = FVector::ZeroVector;      // of its house, on her
	FVector TurnAxis = FVector::UpVector;
	double Least = -140.0, Most = 140.0;      // degrees either way from where it lies stowed
	double Rest = 0.0;                        // where that is: degrees off her bow, clockwise
	FVector GunPivot = FVector::ZeroVector;   // of its guns, on her
	FVector LiftAxis = FVector::RightVector, Slide = FVector::ZeroVector;
	double LiftLeast = -3.0, LiftMost = 40.0, SlideMost = 0.0;
	TArray<FVector> Muzzles;                  // on her, stowed
};

/** A finer ship's small file: her paints and her turrets (her sockets are read as the older models' are). */
struct FShipFineHead
{
	ShipFineCore::Paints Paints;
	/** What each of those paints is to the worn steel's ink (Battle/ShipGritCore). */
	TArray<ShipGritCore::Kind> Kinds;
	TArray<FShipFineTurret> Turrets;
	/** Her length and beam in metres as her file says them ("length", "beam"); 0 where it does not. */
	double Long = 0.0, Beam = 0.0;
	/** Her box in metres, her middle form's: known once that form is in hand (Shape). */
	FVector Least = FVector::ZeroVector, Most = FVector::ZeroVector;
};

/**
 * The finer ships' meshes for one battle (-TheaterSeaFineShips=1): each form of each ship read, painted and put into the
 * picture's buffers once, however many ships are drawn with it. (The procedural mesh the older ships are drawn with keeps
 * every ship's points twice over and hands them to the drawing thread afresh each frame: three forms of a battleship with
 * 250,000 triangles would not bear it.) A near mesh, a battleship's 350,000 points, is read on a thread of its own and is
 * in hand some frames after it is asked for; the others are read when a ship is laid. Game thread only.
 */
class FShipFineStore
{
public:
	/** Paint: as the sea battle's ships are painted (AAirStage::SetShipPaint), with the files' own shade always laid on.
	 * bInMarks: each point carries what the worn steel's ink asks of it (ShipGritCore::MarkOf); without, nothing.
	 * bInEvenShade: that shade kept in the corners of the near forms (ShipFineCore::EvenShade), so that no porthole stands in a
	 * dark star; without, as the files have it. */
	FShipFineStore(double InUnitsPerMetre, const ShipPaintCore::Options& InPaint, const ShipIce::Frost& InFrost, bool bInMarks = false, bool bInEvenShade = false);
	~FShipFineStore();

	/** Whether the game has a finer ship by this name. */
	static bool Has(const FString& Name);
	/** Her small file; null where there is none or it does not read. */
	const FShipFineHead* Head(const FString& Name);
	/** A form's mesh: read now where bNow, else on a thread of its own, null until it is in hand. Her: the ship's own
	 * number and heading, for the ice on her (each ship carries her own; without a frost every ship shares one). */
	TSharedPtr<FShipFineShape, ESPMode::ThreadSafe> Shape(const FString& Name, ShipFineCore::Form Which, bool bNow, int32 Her, double Face, double Clock);
	/** Whether a form's mesh is in hand, or read and only to be taken (Shape gives it at once); asks for nothing. */
	bool InHand(const FString& Name, ShipFineCore::Form Which, int32 Her) const;
	/** The whole of a form as a model of points (for a hull breaking in two), painted; false where there is none. OutMarks:
	 * its points' marks for the worn steel's ink, empty where this store lays none. */
	bool Model(const FString& Name, ShipFineCore::Form Which, FMiniatureMesh& Out, TArray<FVector2D>& OutMarks);
	/** Where her decks, roofs and sides stand, read off her middle form as it was read; null before that. */
	TSharedPtr<ShipDecks::Grid, ESPMode::ThreadSafe> Decks(const FString& Name) const;
	/** Her still figures left out of her near form when that is read: runs of its points (the first, how many), of a form that
	 * has NearPoints of them (another file's are left alone). For a ship whose living crew is drawn (Battle/ShipCrew): said when
	 * she is laid, before her near form is asked for. */
	void LeaveOut(const FString& Name, const std::vector<std::pair<uint32_t, uint32_t>>& Runs, uint32_t NearPoints);
	/** Every ship read from here on with her decks as the air battles' lens can show them (ShipFineCore::Paints::ForTheAir). */
	void PaintForTheAir() { bAir = true; }
	/** The pieces of her light guns and of her second battery kept apart in her near form when that is read, so that each can be drawn on its own (Battle/
	 * ShipGunMounts, Ships/Mounts/<Name>.json): said before her near form is asked for. Null where she has none measured. */
	TSharedPtr<ShipGunMounts::File, ESPMode::ThreadSafe> GunsApart(const FString& Name);
	/** Lets go of a near mesh nobody has asked for in a while (a ship still drawn with it keeps it). Now: seconds. */
	void Tidy(double Now);

private:
	struct FJob;
	struct FHeld
	{
		TSharedPtr<FShipFineShape, ESPMode::ThreadSafe> Made;
		TSharedPtr<FJob, ESPMode::ThreadSafe> Making;
		double AskedAt = 0.0;
		bool bNear = false, bFailed = false;
	};
	/** A mesh's name among those held: the ship, the form and, where there is a frost, whose. */
	FString KeyOf(const FString& Name, ShipFineCore::Form Which, int32 Her) const;
	struct FLeft
	{
		std::vector<std::pair<uint32_t, uint32_t>> Runs;
		uint32_t NearPoints = 0;
	};
	/** (PaintForTheAir.) */
	bool bAir = false;
	double UnitsPerMetre = 100.0;
	ShipPaintCore::Options Paint;
	ShipIce::Frost Frost;
	bool bMarks = false, bEvenShade = false;
	double Now = 0.0;
	TMap<FString, TSharedPtr<FShipFineHead, ESPMode::ThreadSafe>> Heads;
	TMap<FString, FHeld> Shapes;
	TMap<FString, FLeft> Figures;
	TMap<FString, TSharedPtr<ShipGunMounts::File, ESPMode::ThreadSafe>> GunFiles; // (null: looked for, and none)
	TMap<FString, TSharedPtr<ShipDecks::Grid, ESPMode::ThreadSafe>> DeckGrids;
};

/**
 * A finer ship's hull, one of her turrets' houses, or its guns: one run of a shared mesh, drawn as Unreal draws a stored
 * model (its drawing orders handed over once and kept: Campaign/TheaterStillMesh says why), and moved freely.
 */
UCLASS()
class UShipFineComponent : public UMeshComponent
{
	GENERATED_BODY()

public:
	explicit UShipFineComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** Draws groups First to Last (both in) of a mesh: her hull is 0, turret K's house 1 + 2K, its guns 2 + 2K. */
	void Draw(const TSharedPtr<FShipFineShape, ESPMode::ThreadSafe>& Given, int32 First, int32 Last);
	/** Draws one of the pieces kept apart in a near form (FShipFineStore::GunsApart): mount K's (File::At) shield, seats and men are 2K, its
	 * guns 2K + 1, in her hull's own frame. */
	void DrawApart(const TSharedPtr<FShipFineShape, ESPMode::ThreadSafe>& Given, int32 Piece);
	/** Leaves those pieces out of a hull, which others draw now (none: she is whole). Forgotten when Draw gives another mesh. */
	void LeavePieces(const TArray<int32>& Pieces);
	/** How many pieces a mesh keeps apart (0: a form or a ship without). */
	static int32 PiecesOf(const TSharedPtr<FShipFineShape, ESPMode::ThreadSafe>& Of);
	/** The mesh it is drawn from. */
	const TSharedPtr<FShipFineShape, ESPMode::ThreadSafe>& Shape() const { return Drawn; }

	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
	virtual int32 GetNumMaterials() const override { return 1; }
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;
	virtual void BeginDestroy() override;

private:
	TSharedPtr<FShipFineShape, ESPMode::ThreadSafe> Drawn;
	int32 FirstGroup = 0, LastGroup = 0;
	int32 OnlyPiece = -1;     // (DrawApart: that one alone)
	TArray<int32> LeftPieces; // (LeavePieces, in order)
};
