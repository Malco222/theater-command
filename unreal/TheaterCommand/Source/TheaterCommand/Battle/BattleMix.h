#pragma once

#include "Battle/ArmsSound.h"
#include "Battle/DeepSound.h"
#include "Battle/SeaClose.h"
#include "Battle/ShipAlarm.h"
#include "Battle/ShipGunSound.h"
#include "CoreMinimal.h"

class USoundBase;

/**
 * The battles' sound mix as their scenes read it: Content/Data/Sound/mix.json, and with the ship list's row "deepsound"
 * (-TheaterDeepSound, "Battle sound: deep and dramatic") mix-deep.json laid over it (Battle/DeepSound.h). One reader for
 * the land, the air and the sea, so that all three hear the same mix. With the row "armsound" (-TheaterArmsSound) on,
 * mix-arms.json lies over whichever of the two it is (Battle/ArmsSound.h), and with "shipalarm" (-TheaterShipAlarm)
 * mix-alarm.json over that (Battle/ShipAlarm.h), and with "seaclose" (-TheaterSeaClose) mix-sea-close.json over all
 * (Battle/SeaClose.h).
 */
namespace BattleMix
{
	/** The mix's text: false where mix.json cannot be read. bOutDeep: mix-deep.json lies over it. Off, or with that file
	 * missing or unreadable (said once in the log), it is mix.json's own text to the letter, and bOutDeep is false. */
	bool Load(FString& OutText, bool& bOutDeep);

	/** A battle's own rows out of a mix with the deep one laid over it ("sea" or "air"), its dice from Seed. */
	void ReadKit(const FString& Text, const char* Battle, uint64 Seed, DeepSound::Kit& Out);

	/** The ships' light guns out of a mix with the deep one laid over it, their dice from Seed; Out.bOn stays false where the
	 * mix has them off. */
	void ReadLightGuns(const FString& Text, uint64 Seed, ShipGunSound::Guns& Out);

	/** The ships' alarms out of the mix, for the sea or the air, their dice from Seed; Out.bOn stays false with the row off. */
	void ReadAlarm(const FString& Text, bool bAir, uint64 Seed, ShipAlarm::Watch& Out);
	/** The sea and the ships from close by, out of the mix, their dice from Seed; Out.bOn stays false with the row off. */
	void ReadSeaClose(const FString& Text, uint64 Seed, SeaClose::Ears& Out);

	/** The aircraft's guns and collisions out of the mix (row "armsound"); Out.bOn stays false with the row off. */
	void ReadArms(const FString& Text, ArmsSound::Air& Out);

	/** A recording made to play round and round, also one first asked for as a one-shot; handed back (null for null). */
	USoundBase* RoundAndRound(USoundBase* Take);
}
