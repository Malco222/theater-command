#pragma once

#include "CoreMinimal.h"
#include "Battle/HullSeaRide.h"
#include "Battle/HullWash.h"
#include "UObject/StrongObjectPtr.h"

#include <vector>

class AAirStage;
class FFleetSeaSheet;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class UTexture2D;

/**
 * THE SEA AGAINST THE SHIPS in the sea battle's scene (the row "hullsea", -TheaterSeaHull=1; the owner, 25 December 2026: "Make
 * the waves dynamic hitting the hull", "So it just isn't gliding"; Battle/HULL-SEA.md): what ASeaBattle hands it, drawn.
 *
 *  - Rider() carries the show's ships on the waves that are drawn: the real water's own (FFleetSeaSheet::WavesAt), or, where the
 *    stage's level sea is drawn, waves made for them (HullSea::Swells);
 *  - for the ships nearest the eye the water at their sides is worked out, told to the wakes (Tell: heaped up, drawn down and
 *    foaming there), and laid on their plating (Draw), a thin sheet of its own on each, with the ink M_HullWash;
 *  - it says where a wave struck hard (TakeHits), for the spray.
 *
 * The work is plain C++ (Battle/HullSea, HullSeaRide and HullWash; Tools/hull_sea tests it). Looks only.
 */
class FHullSeaScene
{
public:
	struct FRoom
	{
		AActor* Owner = nullptr;
		USceneComponent* Root = nullptr;
		const AAirStage* Stage = nullptr;
		const FFleetSeaSheet* Real = nullptr; // the real water (none: the stage's sea is drawn)
		UTexture2D* Lace = nullptr;
		double UnitsPerMetre = 100.0;
		double Wind = 8.0;                      // metres a second
		double Toward = 0.0;                    // the way it blows, radians from east toward north
		uint64 Seed = 1;
		FLinearColor Sky = FLinearColor::White; // the sky's light over the horizon
		FVector ToSun = FVector::UpVector;      // in the world's axes
		double Brightness = 1.0;                // the unlit inks' share of the day's light
		FLinearColor White = FLinearColor(0.60f, 0.66f, 0.68f, 1.0f); // and the foam's own white in that light
		int32 Order = -1;                       // where the sheets lie among what is seen through (over the foam on the sea, under the spray and the smoke)
	};

	FHullSeaScene() = default;
	~FHullSeaScene();
	FHullSeaScene(const FHullSeaScene&) = delete;
	FHullSeaScene& operator=(const FHullSeaScene&) = delete;

	void Begin(const FRoom& In);
	void End();

	/** Who carries the show's ships (SeaShow::Show::SetRider). */
	SeaShow::Rider* Rider() { return &Riders; }
	/** Or whoever has no show, but ships that keep their places (Battle/AirHullSea). */
	HullSea::Riders& Carrier() { return Riders; }
	/** A ship as she is laid: her model's length, and how far behind the tip of her deck her stem meets the water (metres; below
	 * 0: her model does not tell). */
	void Shape(int32 Key, double Long, double Rake);
	/** The light has changed (Room's Brightness, Sky and ToSun). */
	void Light(double Brightness, const FLinearColor& Sky, const FVector& ToSun);
	/** Each frame before the show's step: the time it goes to, where the eye is on the board and the ship it looks at (-1 none). */
	void Step(double Now, const FVector2D& EyeBoard, int32 LookAt);
	/** Her sides' water, for the wakes (FleetWake::Ship::Wash). */
	void Tell(int32 Key, FleetWake::Ship& Her) const { Riders.Tell(Key, Her); }
	/** Each frame once the ships are laid where they are now: the water on their plating. */
	void Draw();
	/** The waves that struck hard since this was last asked. */
	void TakeHits(std::vector<HullSea::Hit>& Out) { Riders.TakeHits(Out); }
	/** The ride and the side's water of a ship; none for one it does not carry. */
	const HullSea::Ship* Of(int32 Key) const { return Riders.Of(Key); }
	/** What it cost, for the log. */
	void Say() const;

private:
	/** The real water, as the ships' ride asks it. */
	struct FRealWater final : HullSea::DrawnWater
	{
		const FFleetSeaSheet* Sheet = nullptr;
		virtual double At(double X, double Y) const override;
		virtual bool Shown() const override;
		virtual double Significant() const override;
	};
	/** One ship's sheet on her plating. */
	struct FSheet
	{
		TStrongObjectPtr<UProceduralMeshComponent> Mesh;
		TStrongObjectPtr<UMaterialInstanceDynamic> Ink;
		int32 Key = -1;
		bool bMade = false;
	};
	static constexpr int32 SheetsMost = 5;
	static constexpr double SheetsFar = 900.0; // metres from the eye: past that her foam on the sea is all that shows

	FRoom Room;
	FRealWater Real;
	HullSea::Riders Riders;
	TMap<int32, HullWash::Shape> Plates; // (read off a ship's model when her sheet is first laid)
	FSheet Sheets[SheetsMost];
	HullWash::Sheet Laid;
	TArray<FVector> V;
	TArray<FVector2D> Flow, Light, Plate;
	TArray<FColor> C;
	FVector2D Eye = FVector2D::ZeroVector;
	bool bOn = false;
	double DrawSeconds = 0.0;
	int32 Frames = 0, Drawn = 0;

	bool MakeSheet(FSheet& One);
	void Dress(FSheet& One);
	void Hide(FSheet& One);
};
