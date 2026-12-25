// The alarms of the ships an air battle is fought over (the ship list's row "shipalarm", -TheaterShipAlarm; Brian, 25
// December 2026: "Should a ship start playing siren when hit?"): battle stations as the aircraft come near them, and the
// alarm of a ship struck by a torpedo or a heavy bomb, with her men shouting. Which ship, what and when is
// Battle/ShipAlarm.h's; here each take is begun on her and moved with her. With the row off the watch is empty and
// nothing is reached past the first lines.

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
	if (!Eye || (!S.Alarm.Busy() && Aboard.Num() == 0))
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
	if (S.Alarm.Busy())
	{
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
		if (std::find(Hush.begin(), Hush.end(), Aboard[K].Ship) != Hush.end())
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
			Aboard.Add({ Player, Cue.Ship, Cue.Along, Volume });
		}
		if (Cue.bAlarm)
		{
			UE_LOG(LogTheater, Log, TEXT("Air battle: ship %d sounds %s, %.0f m from the ear, %.0f s in (-TheaterShipAlarm)."), Cue.Ship, UTF8_TO_TCHAR(Cue.Take.c_str()), FVector::Dist(At, Ear) / UnitsPerMetre, RealT);
		}
	}
}
