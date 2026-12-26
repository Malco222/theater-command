#pragma once

#include "CoreMinimal.h"

/**
 * The game's pictures got ready ahead (-TheaterPicturesAhead; speed thread, 25 December 2026).
 *
 * The Play icon runs the project as it lies in the editor's own files, and a picture there (an aircraft's paint, a tank's,
 * the filmed smoke) is not yet in the form the graphics chip reads. The engine turns it into that form the first time it is
 * drawn on a Mac and keeps the result in its store (its derived data cache). An aircraft has three such pictures of 2048 or
 * 4096 points a side, and while they are made on the engine's own workers the picture on the screen stands still: 4.3 s as
 * the first Wellington came into a raid in the night of 24 December, 2.6 s for the first LeO 451, and so again for every
 * type a player meets for the first time after an update that brought or changed her pictures.
 *
 * A launch with this word does nothing else: it loads every picture of the project one after another, waits until each is
 * made and kept, says how many there were, how many had to be made and how long that took, and quits. Meant for the end of
 * an update, once. What is ready already takes a moment. It stops where the disk runs short. A player's game never has it.
 */
namespace PicturesAhead
{
	/** Begins where the launch asks for it. */
	void Start();
	void Stop();
}
