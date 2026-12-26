#include "Battle/AirStage.h"

#include "Battle/AirStageGunsTurn.h"
#include "Battle/ShipFineMesh.h"
#include "Battle/ShipGunReach.h"
#include "Battle/ShipTurrets.h"

#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

// ---------------------------------------------------------------------------------------------------------------------
// Every other gun of a ship that points where it fires (rows seasideguns and flyShipSideGuns; the owner, 26 December 2026: "make
// sure all cannons can move around and shoot in a realistic range of motion").
//
// The guns along her sides, 4 to 8 inches, stood as the model was built and never fired; the heavy anti-aircraft rounds of the
// gunnery (ShipGuns) flashed at places on her deck where no gun need be. Now each of those guns that is near enough to be seen
// turns as far as its mounting can (Battle/ShipGunMounts, measured on her own model) and fires at the enemy ships on its own side
// (Battle/ShipSideGuns), and the heavy rounds at aircraft leave the guns that can be laid on them; a destroyer, whose main guns
// are her heavy anti-aircraft guns, trains her turrets on the aircraft (MainGunRound). Battle/AirStageGuns.cpp draws them.

namespace
{
	/** A ship's main turrets go on following an aircraft so long after the last round at it, seconds; past that, fore and aft. */
	constexpr double MainHoldsS = 7.0;
	/** A turret's barrels no farther than this from the way to it, degrees, for a round to leave them. */
	constexpr double MainWithin = 12.0;
	/** Degrees a second a destroyer's guns are lifted after an aircraft. */
	constexpr double MainLiftRate = 14.0;
}

void AAirStage::SetSideGuns(bool bOn)
{
	bSideGuns = bOn && bGunsTurn;
	SideShots.Reset();
}

void AAirStage::SideGunsMayFire(TArray<int32>& Out) const
{
	Out.Reset();
	for (const TPair<int32, FShip>& Pair : Ships)
	{
		if (bSideGuns && Pair.Value.GunsTurn.IsValid() && (Pair.Value.GunsTurn->AnyMay(true) || Pair.Value.GunsTurn->SidesOut > 0))
		{
			Out.Add(Pair.Key);
		}
	}
}

void AAirStage::SideGunsOn(int32 Id, const TArray<FStageFoe>& About)
{
	FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->GunsTurn.IsValid() || !Ship->Hull)
	{
		return;
	}
	Ship->GunsTurn->About.clear();
	// (in her own frame, metres: her bow its -X, her starboard its -Y; without her stretch, which is a few hundredths)
	const FTransform Frame = Ship->Hull->GetComponentTransform();
	for (const FStageFoe& Each : About)
	{
		const FVector On = Frame.InverseTransformPosition(Each.At) / UnitsPerMetre;
		Ship->GunsTurn->About.push_back(ShipSideGuns::Seen{ Each.Key, -On.X, -On.Y, Each.bSmall });
	}
}

bool AAirStage::ServeSideGun(FShip& Ship, int32 K, double Now)
{
	const FGunsTurn& Hers = *Ship.GunsTurn;
	FGunsTurn::FGun& Gun = Ship.GunsTurn->Guns[K];
	if (Now - Gun.Side.RoundAt < ShipSideGuns::HoldsS && Now >= Gun.Side.RoundAt)
	{
		Gun.Lay.ToldAt = Now; // (on an aircraft: it stays where its last round went until the next)
	}
	return ShipSideGuns::Step(Hers.Of(K), Gun.Lay, Gun.Side, Hers.About, Now,
		ShipGunReach::Chance(Ship.Given.Id * 64 + K, Gun.Side.Rounds, static_cast<int32>(FMath::Fmod(Now * 20.0, 1.0e6)))); // (the same battle filmed again fires the same)
}

void AAirStage::SideGunFires(FShip& Ship, int32 K)
{
	const FGunsTurn& Hers = *Ship.GunsTurn;
	const FGunsTurn::FGun& Gun = Hers.Guns[K];
	const ShipSideGuns::Seen* On = nullptr;
	for (const ShipSideGuns::Seen& Each : Hers.About)
	{
		On = Each.Key == Gun.Side.On ? &Each : On;
	}
	if (!On)
	{
		return;
	}
	double Bearing = 0.0, Range = 0.0;
	ShipSideGuns::WayTo(Hers.Of(K), *On, Bearing, Range);
	FStageSideShot& Shot = SideShots.AddDefaulted_GetRef();
	Shot.Ship = Ship.Given.Id;
	Shot.On = On->Key;
	Shot.Mm = Hers.Of(K).Mm;
	Shot.Range = Range;
	SideMuzzle(Ship, K, Shot.Muzzle, Shot.Bore);
}

void AAirStage::SideMuzzle(const FShip& Ship, int32 K, FVector& OutMuzzle, FVector& OutBore) const
{
	const FGunsTurn::FGun& Gun = Ship.GunsTurn->Guns[K];
	const ShipGunMounts::Mount& Of = Ship.GunsTurn->Of(K);
	double Fore = 0.0, Right = 0.0, Up = 0.0;
	// (one of its barrels and then the other)
	ShipGunMounts::Muzzle(Gun.Lay, Of, (Gun.Side.Rounds % 2 ? 0.5 : -0.5) * Of.Apart, Fore, Right, Up);
	const FTransform Frame = Ship.Hull->GetComponentTransform();
	OutMuzzle = Frame.TransformPosition(FVector(-Fore, -Right, Up) * Ship.Stretch * UnitsPerMetre);
	ShipGunMounts::Way(Gun.Lay, Of, Fore, Right, Up);
	OutBore = Frame.TransformVectorNoScale(FVector(-Fore, -Right, Up)).GetSafeNormal();
}

bool AAirStage::HeavyRound(int32 Id, double Mm, const FVector& Aim, double Now, FVector& InOutMuzzle, FVector& OutBore, bool& OutHolds)
{
	OutHolds = false;
	FShip* Ship = Ships.Find(Id);
	if (!bSideGuns || !Ship || !Ship->Hull || Ship->bGone || Ship->bHidden || Ship->SunkAt >= 0.0)
	{
		return false;
	}
	if (Mm >= 200.0 || Ship->Given.Class == TEXT("dd"))
	{
		return MainGunRound(*Ship, Aim, Now, InOutMuzzle, OutBore, OutHolds);
	}
	if (!Ship->GunsTurn.IsValid() || !Ship->GunsTurn->AnyMay(true))
	{
		return false; // (too far off for her guns to be told apart: as before)
	}
	FGunsTurn& Hers = *Ship->GunsTurn;
	std::vector<const ShipGunMounts::Mount*> Of;
	std::vector<ShipGunMounts::Lay*> Lays;
	std::vector<ShipSideGuns::Gun*> Guns;
	TArray<int32> Which;
	bool bAny = false;
	for (int32 K = 0; K < Hers.Guns.Num(); ++K)
	{
		if (Hers.Guns[K].bSide && Hers.Guns[K].bMay)
		{
			Of.push_back(&Hers.Of(K));
			Lays.push_back(&Hers.Guns[K].Lay);
			Guns.push_back(&Hers.Guns[K].Side);
			Which.Add(K);
			bAny |= Hers.Of(K).Most >= ShipSideGuns::HighAngle;
		}
	}
	if (!bAny)
	{
		return false; // (hers are for ships alone)
	}
	const FVector On = Ship->Hull->GetComponentTransform().InverseTransformPosition(Aim) / (Ship->Stretch * UnitsPerMetre);
	const int32 Pick = ShipSideGuns::Round(Of, Lays, Guns, -On.X, -On.Y, On.Z, Now);
	if (Pick < 0)
	{
		OutHolds = true; // (none of hers can point there)
		return true;
	}
	const int32 K = Which[Pick];
	FGunsTurn::FGun& Gun = Hers.Guns[K];
	const ShipGunMounts::Mount& Mount = Hers.Of(K);
	ShipGunMounts::Follow(Gun.Lay, Mount, -On.X - Mount.Fore, -On.Y - Mount.Right, On.Z - Mount.Up, Now);
	Gun.Side.RoundAt = Now;
	Gun.Side.On = -1;
	++Gun.Side.Rounds;
	OutHolds = !ShipGunMounts::Fires(Gun.Lay, Mount); // (its crew is still bringing it round)
	SideMuzzle(*Ship, K, InOutMuzzle, OutBore);
	return true;
}

bool AAirStage::MainGunRound(FShip& Ship, const FVector& Aim, double Now, FVector& InOutMuzzle, FVector& OutBore, bool& OutHolds)
{
	Ship.MainAim = Aim;
	Ship.MainAimAt = Now;
	const FVector Way = Aim - InOutMuzzle;
	const double To = FMath::Atan2(Way.Y, Way.X);
	TArray<TPair<FVector, FVector>> Can; // (the muzzle and the way it points, of each turret laid on it)
	bool bAny = false;
	for (const FShip::FGun& Gun : Ship.Guns)
	{
		TArray<FVector> Muzzles;
		FVector Bore = FVector::ForwardVector;
		bool bNear = false;
		if (Gun.OutAt >= 0.0 || !TurretMuzzles(Ship.Given.Id, Gun.Part, Muzzles, Bore, bNear))
		{
			continue;
		}
		bAny = true;
		if (FMath::Abs(FMath::RadiansToDegrees(FMath::FindDeltaAngleRadians(FMath::Atan2(Bore.Y, Bore.X), To))) <= MainWithin)
		{
			Can.Emplace(Muzzles[Ship.MainRounds % Muzzles.Num()], Bore);
		}
	}
	if (!bAny)
	{
		// (she has none to fire it with: every one of them has been hit; or, drawn without them, as before)
		OutHolds = Ship.Guns.ContainsByPredicate([](const FShip::FGun& Gun) { return Gun.OutAt >= 0.0; });
		return OutHolds;
	}
	OutHolds = Can.Num() == 0;
	if (!OutHolds)
	{
		const TPair<FVector, FVector>& From = Can[Ship.MainRounds++ % Can.Num()];
		InOutMuzzle = From.Key;
		OutBore = From.Value;
	}
	return true;
}

bool AAirStage::MainAimOf(int32 Id, double Now, double& OutBearing, double& OutLift) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->Hull || Ship->MainAimAt < 0.0 || Now < Ship->MainAimAt || Now - Ship->MainAimAt > MainHoldsS)
	{
		return false;
	}
	const FVector On = Ship->Hull->GetComponentTransform().InverseTransformPosition(Ship->MainAim) / UnitsPerMetre;
	OutBearing = FMath::RadiansToDegrees(FMath::Atan2(-On.Y, -On.X));
	OutLift = FMath::RadiansToDegrees(FMath::Atan2(On.Z - 8.0, FMath::Max(1.0, On.Size2D())));
	return true;
}

void AAirStage::TrainOnPlanes(double Now)
{
	for (TPair<int32, FShip>& Pair : Ships)
	{
		FShip& Ship = Pair.Value;
		if (!bSideGuns || Ship.MainAimAt < 0.0 || Ship.Guns.Num() == 0 || Ship.bGone || Ship.SunkAt >= 0.0)
		{
			continue;
		}
		ShipTurrets::Told Told;
		Told.T = Now;
		Told.Key = Pair.Key;
		double Lift = 0.0;
		Told.bAim = MainAimOf(Pair.Key, Now, Told.Bearing, Lift);
		std::vector<ShipTurrets::Mount> Mounts;
		std::vector<ShipTurrets::Shot> None;
		for (const FShip::FGun& Gun : Ship.Guns)
		{
			Mounts.push_back(ShipTurrets::Mount{ Gun.Rest, Gun.Least, Gun.Most });
			Told.Out |= Gun.OutAt >= 0.0 ? 1u << (Mounts.size() - 1) : 0u;
		}
		if (!Ship.MainLay.IsValid())
		{
			Ship.MainLay = MakeShared<ShipTurrets::Battery>();
			ShipTurrets::Told Stowed = Told;
			Stowed.bAim = false;
			ShipTurrets::Step(*Ship.MainLay, Mounts, Stowed, 1.0, 0.0, None); // (from where they lie fore and aft)
		}
		const double Dt = FMath::Clamp(Now - Ship.MainLay->T, 0.0, 1.0);
		const bool bBig = Ship.Given.Class == TEXT("bb"), bSmall = Ship.Given.Class == TEXT("dd");
		ShipTurrets::Step(*Ship.MainLay, Mounts, Told, ShipTurrets::RateOf(bBig, bSmall), 0.0, None);
		Ship.MainLift += FMath::Clamp(Lift - Ship.MainLift, -MainLiftRate * Dt, MainLiftRate * Dt);
		for (int32 K = 0; K < Ship.Guns.Num(); ++K)
		{
			if (Ship.Guns[K].OutAt < 0.0) // (one that was struck stays as it was knocked: GunOut)
			{
				TrainGun(Pair.Key, Ship.Guns[K].Part, Ship.Guns[K].Rest + Ship.MainLay->Turrets[static_cast<size_t>(K)].Off, Ship.MainLift, 0.0);
			}
		}
	}
}

void AAirStage::SideGunsStruckBy(FShip& Ship, const FVector& Mine, double Reach)
{
	if (!bSideGuns || !Ship.GunsTurn.IsValid())
	{
		return;
	}
	const FVector Fit = Ship.Stretch;
	for (int32 K = 0; K < Ship.GunsTurn->Guns.Num(); ++K)
	{
		FGunsTurn::FGun& Gun = Ship.GunsTurn->Guns[K];
		const ShipGunMounts::Mount& Of = Ship.GunsTurn->Of(K);
		// (behind a shield or in a house of thin plate: a burst has to come nearer to it than to a gun in the open, but it is
		// itself a few metres wide)
		if (Gun.bSide && !Gun.Lay.bOut && FVector::Dist(FVector(-Of.Fore * Fit.X, -Of.Right * Fit.Y, Of.Up * Fit.Z), Mine) <= ShipGunReach::OfSide(Reach))
		{
			ShipGunMounts::PutOut(Gun.Lay, Of, ShipGunReach::Chance(Ship.Given.Id, 100 + K, 3));
		}
	}
}
