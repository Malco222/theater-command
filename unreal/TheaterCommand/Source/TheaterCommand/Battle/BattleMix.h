#pragma once

#include "Battle/DeepSound.h"
#include "CoreMinimal.h"

class USoundBase;

/**
 * The battles' sound mix as their scenes read it: Content/Data/Sound/mix.json, and with the ship list's row "deepsound"
 * (-TheaterDeepSound, "Battle sound: deep and dramatic") mix-deep.json laid over it (Battle/DeepSound.h). One reader for
 * the land, the air and the sea, so that all three hear the same mix.
 */
namespace BattleMix
{
	/** The mix's text: false where mix.json cannot be read. bOutDeep: mix-deep.json lies over it. Off, or with that file
	 * missing or unreadable (said once in the log), it is mix.json's own text to the letter, and bOutDeep is false. */
	bool Load(FString& OutText, bool& bOutDeep);

	/** A battle's own rows out of a mix with the deep one laid over it ("sea" or "air"), its dice from Seed. */
	void ReadKit(const FString& Text, const char* Battle, uint64 Seed, DeepSound::Kit& Out);

	/** A recording made to play round and round, also one first asked for as a one-shot; handed back (null for null). */
	USoundBase* RoundAndRound(USoundBase* Take);
}
