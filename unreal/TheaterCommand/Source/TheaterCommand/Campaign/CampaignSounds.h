#pragma once

#include "CoreMinimal.h"

class UObject;
struct FViewFleet;

/**
 * The game's sound effects: an army setting off, a gun, a ship under way, the stamp of an order given.
 *
 * The sounds are made by Tools/make_sounds.mjs and brought in by Tools/build_sounds.sh; each is known here by
 * its file's name ("tank_engine", "rifles"). If the sounds have not been made, or one is missing, nothing
 * plays and nothing fails.
 */
namespace CampaignSounds
{
	/** Plays an effect now. Volume and Pitch are multiples of the sound as it was made. */
	void Play(const UObject* World, const TCHAR* Name, float Volume = 1.0f, float Pitch = 1.0f);

	/** Plays an effect after a pause, in seconds. */
	void PlayLater(const UObject* World, const TCHAR* Name, float Seconds, float Volume = 1.0f);

	/** Turns the effects on or off (the N key). Returns whether they are now on. */
	bool Toggle();
	bool IsOn();
	void SetOn(bool bOn);

	/** What an army of these kinds of corps sounds like setting off: tracks, lorries, hooves or boots. */
	const TCHAR* OfArmy(const TArray<FString>& Kinds, const FString& Nation);

	/**
	 * What a unit ordered on the BUILD screen sounds like, by what it is ("arm", "heavy", "mg", "para", "ftr"): there an
	 * order's key need not say it, since a guards division, a cadre and the paratroopers go by keys of their own. A ship
	 * has none here: null.
	 */
	const TCHAR* OfUnit(const FString& Id);

	/** What a thing ordered from the arsenal sounds like ("corps:arm", "air:bmr", "ship:bb", "work:factory"). */
	const TCHAR* OfOrder(const FString& Key);

	/**
	 * What a fleet answers with when it is clicked or given an order: its first ship in the order the map's piece shows
	 * them (battleship, carrier, cruiser, destroyer, submarine). A fleet known only from a report, or a null, is a ship
	 * far off. Play() knows these names: see ShipSounds in CampaignSounds.cpp.
	 */
	const TCHAR* OfFleet(const FViewFleet* Fleet);

	/** Whether ships answer a click (release 2, row shipanswers; Brian, 25 December 2026). Off: they are silent, as before. */
	bool ShipsAnswer();
}
