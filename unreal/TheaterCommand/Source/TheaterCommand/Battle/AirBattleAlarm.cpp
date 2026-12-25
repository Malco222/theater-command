// The alarms of the ships an air battle is fought over (the ship list's row "shipalarm", -TheaterShipAlarm; Brian, 25
// December 2026: "Should a ship start playing siren when hit?", "I was thinking different alert sounds"): the raid's own as
// the aircraft come near them, a torpedo running at one, the siren of a ship struck by a torpedo or a heavy bomb, with her
// men shouting, a fire, the order to leave her, her hull. Which ship, what and when is Battle/ShipAlarm.h's; here it is told
// what threatens each, and each take is begun on her and moved with her. With the row off the watch is empty and nothing is
// reached past the first lines.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirStage.h"
#include "Battle/BattleMix.h"
#include "Camera/CameraActor.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TheaterCommand.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

void AAirBattle::AlarmOpen(const FString& MixText)
{
	FAirBattleState& S = *State;
	BattleMix::ReadAlarm(MixText, true, S.Recording.Seed ? S.Recording.Seed : 238, S.Alarm);
	if (!S.Alarm.bOn)
	{
		return;
	}
	TWeakObjectPtr<AAirBattle> Weak(this);
	S.Alarm.Dice.Has = [Weak](const std::string& Name) { return Weak.IsValid() && Weak->SoundOf(UTF8_TO_TCHAR(Name.c_str())) != nullptr; };
	for (const std::string& Name : S.Alarm.Names())
	{
		SoundOf(UTF8_TO_TCHAR(Name.c_str())); // (fetched now, not in the fight)
	}
}

void AAirBattle::ShipAlarms()
{
	FAirBattleState& S = *State;
	const bool bLook = S.Alarm.Looks(RealT);
	if (!Eye || (!bLook && Aboard.Num() == 0))
	{
		return;
	}
	const FVector Ear = Eye->GetActorLocation();
	const double SeaUp = World(0.0, 0.0, 0.0).Z;
	// (where the stage has her, sinking or not, else where the battle has her)
	auto Place = [this, &S](int32 Key, double Along, FVector& Out)
	{
		for (const AirShow::Ship& Ship : S.Show.Ships())
		{
			if (Ship.Id != Key)
			{
				continue;
			}
			Out = World(Ship.At.X, Ship.At.Y, Ship.At.Z);
			if (Stage)
			{
				Stage->ShipAt(Key, Out);
			}
			Out += WorldVector(Along * FMath::Sin(Ship.Face), Along * FMath::Cos(Ship.Face), 12.0);
			return true;
		}
		return false;
	};
	std::vector<ShipAlarm::Cue> Play;
	std::vector<int> Hush;
	if (bLook)
	{
		const bool bPlanes = S.Alarm.Has("planes"), bTorpedoes = S.Alarm.Has("torpedo"), bFires = S.Alarm.Has("fire");
		std::vector<ShipAlarm::Ship> Ships;
		for (const AirShow::Ship& Ship : S.Show.Ships())
		{
			FVector At = FVector::ZeroVector;
			if (!Place(Ship.Id, 0.0, At))
			{
				continue;
			}
			ShipAlarm::Ship One;
			One.Key = Ship.Id;
			One.Nation = Ship.Nation;
			One.Class = Ship.Class;
			One.Metres = FVector::Dist(At, Ear) / UnitsPerMetre;
			One.bUp = At.Z > SeaUp; // (her deck still above water)
			One.bSinking = S.AlarmSinking.count(Ship.Id) != 0; // (as it is shown: the battle has her sunk before the blow is seen)
			One.Down = One.bUp ? 0.0 : 1.0; // (how far down is not told here: her steel groans by the time she takes)
			if (One.bUp && !One.bSinking && !Ship.bSunk)
			{
				One.bFire = bFires && Stage && Stage->FiresOn(Ship.Id, S.Show.AirNow()) > 0;
				for (const AirShow::PlaneOut& Plane : S.Show.Planes())
				{
					if (bPlanes && Plane.Side != Ship.Side && Plane.bShown && !Plane.bFalling && !Plane.bOnGround)
					{
						One.Planes = FMath::Min(One.Planes, std::hypot(Plane.At.X - Ship.At.X, Plane.At.Y - Ship.At.Y));
					}
				}
				// (a torpedo on its way down from the aircraft: let go at her, it is with her TorpedoWait later)
				for (const AirShow::Thing& Falls : S.Show.Things())
				{
					if (!bTorpedoes || !Falls.bTorpedo || Falls.Kind != AirShow::ThingKind::Bomb)
					{
						continue;
					}
					const double Fast = FMath::Max(std::hypot(Falls.Vel.X, Falls.Vel.Y), 1.0);
					const double Runs = std::hypot(Falls.At.X - Ship.At.X, Falls.At.Y - Ship.At.Y) / AirShow::Show::TorpedoWait / Fast;
					const double Then = ShipAlarm::RunsAtHer({ Falls.At.X, Falls.At.Y, Falls.Vel.X * Runs, Falls.Vel.Y * Runs }, { Ship.At.X, Ship.At.Y, 0.0, 0.0 }, Ship.Long, 60.0);
					One.Torpedo = FMath::Min(One.Torpedo, Then);
				}
			}
			Ships.push_back(std::move(One));
		}
		S.Alarm.Frame(RealT, Ships, Play, Hush);
	}
	for (int32 K = Aboard.Num() - 1; K >= 0; --K)
	{
		UAudioComponent* Player = Aboard[K].Player.Get();
		FVector At = FVector::ZeroVector;
		if (!Player || !Player->IsPlaying() || !Place(Aboard[K].Ship, Aboard[K].Along, At))
		{
			Aboard.RemoveAtSwap(K); // (played out)
			continue;
		}
		if (!Aboard[K].bHull && std::find(Hush.begin(), Hush.end(), Aboard[K].Ship) != Hush.end())
		{
			Player->FadeOut(0.35f, 0.0f);
			Aboard.RemoveAtSwap(K);
			continue;
		}
		Player->SetWorldLocation(At);
		Player->SetVolumeMultiplier(Aboard[K].Volume * MasterGain);
	}
	for (const ShipAlarm::Cue& Cue : Play)
	{
		FVector At = FVector::ZeroVector;
		USoundBase* Take = SoundOf(UTF8_TO_TCHAR(Cue.Take.c_str()));
		if (!Take || !Place(Cue.Ship, Cue.Along, At))
		{
			continue;
		}
		const float Volume = static_cast<float>(FMath::Pow(10.0, Cue.Db / 20.0));
		if (UAudioComponent* Player = Lay(Take, &At, FamilyOf(UTF8_TO_TCHAR(Cue.Family.c_str())), Volume * MasterGain, 0.0f, Cue.bAlarm ? 3.0f : 0.0f))
		{
			Aboard.Add({ Player, Cue.Ship, Cue.Along, Volume, Cue.bHull });
		}
		if (Cue.bAlarm || Cue.bHull)
		{
			UE_LOG(LogTheater, Log, TEXT("Air battle: ship %d sounds %s, %.0f m from the ear, %.0f s in (-TheaterShipAlarm)."), Cue.Ship, UTF8_TO_TCHAR(Cue.Take.c_str()), FVector::Dist(At, Ear) / UnitsPerMetre, RealT);
		}
	}
}
