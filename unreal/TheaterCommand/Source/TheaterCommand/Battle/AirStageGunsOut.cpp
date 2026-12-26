#include "Battle/AirStage.h"

#include "Battle/AirStageGunsTurn.h"
#include "Battle/ShipFineMesh.h"
#include "Battle/ShipGunPlaces.h"
#include "Battle/ShipGunReach.h"
#include "Battle/ShipScarCore.h"

#include "TheaterCommand.h"

// ---------------------------------------------------------------------------------------------------------------------
// Guns that are hit are out for the rest of the battle (rows seagunsout and flyShipGunsOut). The owner, 26 December 2026: "if a
// gun is hit it is then out of commission and cant keep shooting".
//
// A main turret: in a battle at sea the rules say which of a ship's turrets are out (src/battle/sea/sim.ts gunsOut) and the show
// lands a shell on it (SeaShow's GunOut); the scene calls GunOut here for what is seen, and trains it no more
// (Battle/ShipTurrets.h). One that a burst of the stage's own falls on is told back (TakeTurretsStruck), so that no turret that is
// seen to be hit goes on firing. A light gun, or one along her side: every burst on a finer ship's deck puts out those it reaches
// (Battle/ShipGunReach).

void AAirStage::SetGunsOut(bool bOn)
{
	bGunsOut = bOn && FineShips.IsValid();
	TurretsStruck.Reset();
	Looks.KeepMarks(ScarredSteel() || bGunsOut);
}

bool AAirStage::GunOut(int32 Id, const FString& Mount, const FString& Strike, double Now, double Side)
{
	FShip* Ship = Ships.Find(Id);
	if (!Ship || Ship->bGone || !Ship->FineHull)
	{
		return false;
	}
	const int32 K = Ship->Guns.IndexOfByPredicate([&Mount](const FShip::FGun& Each) { return Each.Part == Mount && Each.Mount; });
	if (K == INDEX_NONE)
	{
		return false;
	}
	FShip::FGun& Gun = Ship->Guns[K];
	if (Gun.OutAt >= 0.0)
	{
		return true;
	}
	Gun.OutAt = Now;
	const bool bShell = Strike.StartsWith(TEXT("shell_"));
	const double U = UnitsPerMetre;
	// On its roof, toward the side its guns look to and off its middle a little: in its own frame, then in hers.
	const FBox Box = Gun.Mount->CalcBounds(FTransform::Identity).GetBox();
	const FVector Way = -Gun.Slide.GetSafeNormal(); // (its guns run back along Slide)
	const double Chance = ShipGunReach::Chance(Id, K, 0), Aside = ShipGunReach::Chance(Id, K, 1) - 0.5;
	const FVector Across(-Way.Y, Way.X, 0.0);
	FVector Seat = Box.GetCenter() + FVector(Way.X, Way.Y, 0.0) * (0.35 * Box.GetExtent().X * Chance) + Across * (0.7 * Aside * Box.GetExtent().Y);
	Seat.Z = Box.Max.Z;
	const FTransform Lies = Gun.Mount->GetRelativeTransform();
	const FVector Mine = Lies.TransformPosition(Seat) / U, Points = Lies.TransformVectorNoScale(Way);
	if (bShell)
	{
		++Ship->Hits;
		WakeStruck(Id, Strike);
		if (Ship->FirstHitAt < 0.0)
		{
			Ship->FirstHitAt = Now;
		}
		Jolt(*Ship, ShipRock::BlowOf(TCHAR_TO_UTF8(*Strike)), Side != 0.0 ? Side : Looks.SideOf(Id), Mine.X / FMath::Max(Ship->Long, 1.0), Now);
		if (Ship->bCrew)
		{
			CrewStruck(*Ship, Strike, Side, Now, K, Mine);
		}
	}
	const FString Row = UTF8_TO_TCHAR(ShipGunReach::RowOf(TCHAR_TO_UTF8(*Strike)));
	// (and the light guns up there and round it: until 26 December one stood on the roof of a turret that was blown in, its men
	// about it, as if nothing had been)
	if (!Row.IsEmpty())
	{
		GunsStruckBy(*Ship, Row, Mine, INDEX_NONE);
	}
	FShipLie Lie;
	LieOf(*Ship, Lie);
	// (never under a metre: from 0.9 m on flames lick out of it, hull_smoke.flame_from_m)
	const double Wide = FMath::Clamp(0.22 * 2.0 * Box.GetExtent().Y / U, 1.0, 2.2);
	// (one that goes down takes no fire of its own: her end has the fires)
	Looks.TurretOut(Id, Lie, Mine, Points, Row, Wide, Ship->SunkAt >= 0.0 ? 0.0 : ShipGunReach::Smokes(Id, K), Now, Effects);
	if (ScarredSteel() && !Ship->FineName.IsEmpty() && Strike != TEXT("burst"))
	{
		// (the ink's own frame: her bow and her right hand plus, where the model has them minus; the turret's piece turns with it)
		const ShipScarCore::Size Size = ShipScarCore::BurstOf(TCHAR_TO_UTF8(Row.IsEmpty() ? TEXT("how150") : *Row), false, Chance);
		const FVector At = Seat / U + FVector(0.0, 0.0, Lies.GetLocation().Z / U);
		Ship->Scars.Take(static_cast<float>(-At.X), static_cast<float>(-At.Y), static_cast<float>(At.Z), ShipScarCore::HouseOf(K), Size, Now, 0.0);
		Ship->Scars.Take(static_cast<float>(-Mine.X), static_cast<float>(-Mine.Y), static_cast<float>(Mine.Z), 0, ShipScarCore::RoundOf(Size), Now, 0.0);
	}
	return true;
}

bool AAirStage::IsGunOut(int32 Id, const FString& Gun) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship)
	{
		return false;
	}
	if (Ship->Guns.ContainsByPredicate([&Gun](const FShip::FGun& Each) { return Each.Part == Gun && Each.OutAt >= 0.0; }))
	{
		return true;
	}
	if (Gun.StartsWith(TEXT("sec.")) && Ship->GunsTurn.IsValid())
	{
		const std::string Name(TCHAR_TO_UTF8(*Gun.RightChop(4)));
		for (int32 K = 0; K < Ship->GunsTurn->Guns.Num(); ++K)
		{
			if (Ship->GunsTurn->Guns[K].bSide && Ship->GunsTurn->Of(K).Gun == Name)
			{
				return Ship->GunsTurn->Guns[K].Lay.bOut;
			}
		}
		return false;
	}
	FString N;
	if (Ship->LightGuns.IsValid() && Gun.Split(TEXT("aa."), nullptr, &N) && N.IsNumeric())
	{
		for (const ShipGunPlaces::Place& Each : Ship->LightGuns->Places())
		{
			if (Each.N == FCString::Atoi(*N))
			{
				return Each.bOut;
			}
		}
	}
	return false;
}

void AAirStage::GunsStruckBy(FShip& Ship, const FString& Row, const FVector& Mine, int32 Turret)
{
	const double Reach = ShipGunReach::Of(TCHAR_TO_UTF8(*Row));
	if (Turret != INDEX_NONE && ShipGunReach::Turrets(TCHAR_TO_UTF8(*Row)) && Ship.Guns[Turret].OutAt < 0.0)
	{
		TurretsStruck.Emplace(Ship.Given.Id, Turret);
	}
	if (!(Reach > 0.0) || Ship.File.IsEmpty())
	{
		return;
	}
	SideGunsStruckBy(Ship, Mine, Reach);
	// (her light guns lie in her model's frame, bow and starboard plus; drawn Stretch times that)
	const FVector Fit = Ship.Stretch;
	const std::vector<ShipGunPlaces::Place>& Places = LightGunsOf(Ship).Places();
	for (size_t G = 0; G < Places.size(); ++G)
	{
		const ShipGunPlaces::Place& Each = Places[G];
		if (!Each.bOut && FVector::Dist(FVector(-Each.Fore * Fit.X, -Each.Right * Fit.Y, Each.Up * Fit.Z), Mine) <= Reach)
		{
			LightGunOut(Ship, static_cast<int32>(G));
		}
	}
}

void AAirStage::LightGunOut(FShip& Ship, int32 Place)
{
	ShipGunPlaces::Ship& Guns = LightGunsOf(Ship);
	Guns.PutOut(static_cast<size_t>(Place));
	if (!Ship.GunsTurn.IsValid())
	{
		return;
	}
	LightGunStands(Ship, Place);
}
