#pragma once

#include <algorithm>

/**
 * When a live ground battle's rules are asked for their next piece, and up to when (FLandLive's thread). Plain C++, so
 * the cloud tests it without Unreal (Tools/land_live/pace.sh).
 *
 * The rules fight in whole steps of a tenth of a battle second (DT, src/battle/core/types.ts), and TC.landTo rounds what
 * it is asked for to the nearest. Asked for less than half a step it fights nothing, and answers a piece with nothing in
 * it. The thread asked as soon as it was behind by anything at all, and again at once: so half of all the time, from the
 * moment the picture had moved on until half a step was due, it made pieces with nothing in them, some 2,000 a second in
 * the cloud. The game thread takes one a frame, so they piled up before the real ones, and the picture then waited on
 * them: its clock held, and up to 12 ms of a frame went on reading them.
 * On the Mac, 22 December 2026, taking in the pieces was 5 to 9 ms of every frame at Vinnitsa and Tula, and the battle ran
 * at x3 where x4 was asked. (How much of that these pieces were is for the Mac to say: "-TheaterLandEmptyPieces" against
 * none, the jobs line's LandPumpLive and battle seconds a real second.)
 */
namespace LandLivePace
{
	/** One step of the rules, battle seconds (DT, src/battle/core/types.ts). */
	constexpr double Step = 0.1;
	/** The most asked for in one call, so an order given meanwhile waits no longer than that. */
	constexpr double Most = 0.5;

	/** Whether a step is due: the rules have fought to Fought and are wanted at Target. bEmpty: asked as soon as they are
	 * behind at all, as before 22 December ("-TheaterLandEmptyPieces", to measure one against the other). */
	inline bool Due(double Fought, double Target, bool bEmpty = false)
	{
		return bEmpty ? Fought + 1e-6 < Target : Fought + 0.5 * Step <= Target;
	}

	/** Up to when they are asked to fight, a step being due. */
	inline double To(double Fought, double Target)
	{
		return std::min(Target, Fought + Most);
	}
}
