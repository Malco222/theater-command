#pragma once

#include "CoreMinimal.h"

/**
 * (Speed, 25 December 2026.) WHAT THE LAUNCH CAN BEGIN BEFORE IT IS ASKED FOR, beside the campaign map's ground
 * (Campaign/GroundAhead.h). Each behind a switch of its own, 0 as it comes, read once as the game's module starts.
 *
 * tc.Speed.AssetsAhead: THE ENGINE'S SEARCH OF ITS ASSET FILES. A -game run of the editor's build has no ready-made list
 * of its assets. In all 46 launches of 23 December whose logs carry the engine's own lines, the engine begins to look
 * through every asset file (13,577 of them in 1,896 folders, nearly all the engine's own and its plugins') only as the
 * very last thing of its start, when the map is loaded and the campaign table stands, and the start stands still for it:
 * 0.50 to 1.82 s, 0.69 at the median ("AssetRegistryGather time"). The game's module starts 3.4 to 7.0 s before that.
 * With the switch on the same search is begun there, on the engine's own thread for it, as the editor does at its
 * start, and at the engine's last step (where it waited before) whatever is left of it is waited for. So the engine
 * has the same list of assets when its start is over, either way; nothing of the game's own reads that list.
 *
 * What it does on the Mac is not known until it has run there: the engine's sources are not at hand in the cloud. The log
 * tells it. With the switch on, "Assets ahead: ... begun as the game starts; the call took N ms" (a long call would mean
 * the engine searched at once and inside the call: nothing gained, nothing lost), then "Assets ahead: ... N ms were left
 * to wait" at the end, beside the engine's own "AssetRegistryGather time" and "(Engine Initialization) Total time".
 */
namespace LaunchAhead
{
	/** The module's start, after the release 2 ship list has set its rows: begins what the switches ask for. Only in the game (-game), never in the editor or a command-line tool. */
	void Begin();

	/**
	 * What a switch that is read as the module starts is asked to be: what the console's variable holds (Held: as it
	 * comes, or as the ship list has set it), or what "-TheaterSet=...,<Name>=N,..." says, which the table applies to the
	 * variables only when it is laid (TheaterSpeed::ApplyCommandLineSets), too late for the module's start.
	 */
	int32 WishAtStart(const TCHAR* Name, int32 Held);
}
