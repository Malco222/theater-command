#pragma once

#include "CoreMinimal.h"

/**
 * (Release 2, 22 December 2026, tc.Speed.Tell. Brian's "very choppy" evening of 15 December ran at 18 pictures a second:
 * an older copy of the game stood open behind it, and the Mac was on its battery in Low Power Mode. Neither is the
 * game's to mend, and nothing said so.) A quiet word when something outside the game slows it: Low Power Mode on, or
 * another copy of the game open. Two of the Mac's own small tools are asked, on a thread of its own, every twenty
 * seconds on the start screen and every two minutes in a war, and never while a battle or the month runs, with the
 * window behind another, or in a test's run. It is only told: nothing is closed, stopped or changed.
 *
 * On the start screen the words stand at the left of its title band while the reason stands; in a war the news line says
 * them once. On anything but a Mac nothing is asked and nothing said.
 */
namespace SlowedMac
{
	/** Once a frame from the player's tick: asks the Mac when the next look is due. */
	void Tick(double Now, bool bMayLook, bool bStartScreen);

	/** What slows the Mac now, in words for the player; empty where nothing does or the switch is off. */
	const FText& Words();

	/** True once for each reason in a run, with its words: for the map's news line. */
	bool TakeNews(FString& OutWords);
}
