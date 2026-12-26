#include "Battle/AirStage.h"

#include "Battle/AirFeed.h"
#include "Battle/AirHullSea.h"
#include "Battle/HullSeaScene.h"
#include "Battle/StageHull.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "TheaterCommand.h"

// ---------------------------------------------------------------------------------------------------------------------
// The sea against the ships under an air battle (the row flyHullSea; AIR-SCENE.md item 213, Battle/HULL-SEA.md). The owner, 25
// December 2026, of ships at sea: "Make the waves dynamic hitting the hull", "So it just isn't gliding". What the sea battles'
// ships have (the row hullsea), for those that keep their places while planes come at them. Who is carried how is
// Battle/AirHullSea.h's; the water on their plating is drawn by FHullSeaScene, the foam beside them by the wakes' own sheet.

bool AAirStage::SetHullSea(bool bOn, const FVector2D& Breeze)
{
	HullWaves.Reset();
	if (!bOn || !bRocking || !Wakes.IsValid())
	{
		return false;
	}
	if (!LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_HullWash.M_HullWash")))
	{
		UE_LOG(LogTheater, Warning, TEXT("Stage: M_HullWash is missing (run Tools/build_content.sh once to make it): the sea does not climb the ships' sides."));
		return false;
	}
	HullWaves = MakeShared<FStageHull>();
	FHullSeaScene::FRoom Room;
	Room.Owner = this;
	Room.Root = Root;
	Room.Stage = this;
	Room.Lace = LaceOfSea();
	Room.UnitsPerMetre = UnitsPerMetre;
	// (as strong as the sea is drawn: MovingSea has 7.5 m/s where no battle gives it a wind of its own; its way is the smoke's)
	Room.Wind = SeaWind > 0.0 ? FMath::Clamp(SeaWind, 2.0, 14.0) : 7.5;
	const FVector Down = GetActorTransform().InverseTransformVectorNoScale(FVector(Breeze.X, Breeze.Y, 0.0));
	Room.Toward = FMath::Atan2(Down.X, Down.Y); // (from the board's east, the stage's Y, toward its north, its X)
	Room.Seed = 212;
	Room.ToSun = TowardSun();
	Room.Order = -45; // (over the wakes' sheet, SetWakes, and under all that is drawn over that)
	HullWaves->Scene.Begin(Room);
	LightHull(0.98, FLinearColor(0.57f, 0.62f, 0.71f)); // (a clear day's, as SetWakes begins: LightWakes tells the weather's from there)
	return true;
}

void AAirStage::LightHull(double Brightness, const FLinearColor& Sky)
{
	if (HullWaves.IsValid())
	{
		HullWaves->Scene.Light(Brightness, Sky, TowardSun());
	}
}

void AAirStage::StepHull(double Now, const FVector& EyeWorld)
{
	// (one that has gone under or out of sight is not asked after again: RockShips passes her by)
	for (TPair<int32, FStageHull::FHers>& Pair : HullWaves->Ships)
	{
		const FShip* Ship = Pair.Value.bNow ? Ships.Find(Pair.Key) : nullptr;
		if (Pair.Value.bNow && (!Ship || Ship->bGone || Ship->bHidden || !Ship->Hull))
		{
			Pair.Value.bNow = false;
			HullWaves->Scene.Carrier().Leave(Pair.Key);
		}
	}
	const FVector Local = GetActorTransform().InverseTransformPosition(EyeWorld) / UnitsPerMetre;
	// (the board's metres: X east, the stage's Y; Y north, its X)
	HullWaves->Scene.Step(Now, FVector2D(Local.Y, Local.X), -1);
	// (nothing in an air battle asks for the waves that struck)
	HullWaves->Scene.TakeHits(HullWaves->Hits);
}

ShipRock::Lean AAirStage::RideWaves(const FShip& Ship, double Now, double Off, double Keeps, double Speed, double Came, const ShipRock::Lean& Table)
{
	const int32 Id = Ship.Given.Id;
	const double Share = Ship.bHarbour || Ship.Given.Class == TEXT("ss") ? 0.0 : AirHullSea::ShareAt(Off);
	FStageHull::FHers* Known = HullWaves->Ships.Find(Id);
	if (Share <= 0.0)
	{
		if (Known && Known->bNow)
		{
			Known->bNow = false;
			HullWaves->Scene.Carrier().Leave(Id);
		}
		return Table;
	}
	if (!Known)
	{
		Known = &HullWaves->Ships.Add(Id);
		// (her hull's own beam, as LayWakes takes it: the model's is a carrier's flight deck)
		Known->Beam = FMath::Min(Ship.Beam, AirFeed::HullOf(TCHAR_TO_UTF8(*Ship.Given.Class), TCHAR_TO_UTF8(*Ship.Given.Name), TCHAR_TO_UTF8(*Ship.Given.Nation)).Beam);
		// (her model tells where her stem meets the water, as ASeaBattle asks it: the tip of her deck stands metres ahead of that)
		FVector StemWorld = FVector::ZeroVector, StemWay = FVector::ZeroVector;
		if (SocketAt(Id, TEXT("wake.bow"), StemWorld, StemWay))
		{
			const FVector Local = GetActorTransform().InverseTransformPosition(StemWorld) / UnitsPerMetre;
			const double Ahead = (Local.Y - Ship.Given.At.X) * FMath::Sin(Ship.Given.Face) + (Local.X - Ship.Given.At.Y) * FMath::Cos(Ship.Given.Face);
			const double Told = 0.5 * Ship.Long - Ahead;
			Known->Rake = Told > 0.0 && Told < 0.08 * Ship.Long ? Told : -1.0;
		}
		HullWaves->Scene.Shape(Id, Ship.Long, Known->Rake);
	}
	AirHullSea::Berth Her;
	Her.Key = Id;
	Her.Class = TCHAR_TO_UTF8(*Ship.Given.Class);
	Her.X = Ship.Given.At.X;
	Her.Y = Ship.Given.At.Y;
	Her.Face = Ship.Given.Face;
	Her.Long = Ship.Long;
	Her.Beam = Known->Beam;
	Her.Speed = Speed;
	Her.Came = Came;
	Her.bAfloat = Ship.How.IsEmpty();
	Her.How = TCHAR_TO_UTF8(*Ship.How);
	Known->bNow = true;
	const ShipRock::Lean Waves = AirHullSea::Carry(HullWaves->Scene.Carrier(), Now, Her);
	const ShipRock::Lean Blows = Ship.Rocks.Moving(Now) ? Ship.Rocks.Lies(BodyOf(Ship), Now, 0.0) : ShipRock::Lean();
	return AirHullSea::Mixed(Table, Blows, Waves, Share, Keeps);
}

void AAirStage::TellHull(FleetWake::Scene& Out) const
{
	for (FleetWake::Ship& Her : Out.Ships)
	{
		const FStageHull::FHers* Known = HullWaves->Ships.Find(Her.Key);
		if (Known && Known->bNow)
		{
			Her.Rake = Known->Rake;
			HullWaves->Scene.Tell(Her.Key, Her);
		}
	}
}

bool AAirStage::HullAtSides() const
{
	return !HullWaves->Scene.Carrier().Sided().empty();
}

void AAirStage::DrawHull()
{
	HullWaves->Scene.Draw();
}
