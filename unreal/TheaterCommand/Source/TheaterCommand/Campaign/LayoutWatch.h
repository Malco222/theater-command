#pragma once

#include "CoreMinimal.h"

/**
 * The layout watch (release 2, for Brian's 11 December 2026 01:06Z: "when picking a faction, the screen would jump around a
 * lot. Every time you clicked to the next faction in the menu ... Make sure this is fixed throughout the game in all the
 * menus"). A check for test runs only, off unless the run says -TheaterLayoutWatch; a player never has it.
 *
 * Every frame it notes where each line of words was drawn on the screen. When the screen changes (a click lays a card or a
 * page out afresh) it waits for the screen to come to rest, then compares every frame drawn on the way with the rest: a
 * line drawn somewhere else for a frame or two, before it came to its place, is a jump the player saw. Each such change
 * is one log line, "Layout watch: JUMP ...", with the lines that jumped, by how much and for how many frames; a change
 * that drew every line in its place at once is counted and logged as "Layout watch: steady ...". Lines that move in every
 * frame (labels that ride the map as the camera glides) are left out, so the map's own movement is not read as a jump.
 */
namespace LayoutWatch
{
	/** Starts the watch where the run asks for it (-TheaterLayoutWatch). */
	void Start();
	void Stop();
}
