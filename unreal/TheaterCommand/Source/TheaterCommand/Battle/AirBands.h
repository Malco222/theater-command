#pragma once

#include "CoreMinimal.h"
#include "Async/ParallelFor.h"

/**
 * A big picture painted on the pool's threads in small bands of rows, so that nothing else ever waits long for one.
 *
 * The air battle's ground and its take-off field are 8 to 16 million texels painted while the opening already plays, at
 * the background's priority. Until 24 December 2026 they were cut in bands of 64 rows, and the engine's own loop put two
 * of those to a batch: one batch held its thread 0.5 to 1.2 s, and the draw thread, whose own small jobs stand in the same
 * pool, stood still until it was done (13 raid logs of the Mac, 24 close-up bombers hung 2 s into the flyover: the picture
 * then still for 1.1 to 2.5 s where the ground was being painted, its long frames as long as a batch, the last one ending
 * with the painter's last loop; 0.4 s where the ground was done before). The same waits drew out the opening's black, which lifts
 * once the frames come quick. Every painter here gives the same bytes whatever the bands, so a band is a few milliseconds'
 * work now, and each is a batch of its own (EParallelForFlags::Unbalanced: without it the engine would put the small bands
 * together into the same long batches again).
 */
namespace AirBands
{
	/** Rows a band (timed off the Mac, 24 December 2026: no band of paint over 14 ms, none of shadow over 9). */
	static constexpr int32 PaintEach = 2;
	static constexpr int32 ShadeEach = 32;

	/** Do(Row0, Row1) for every band of Each rows of High, on the pool's threads; back when all are done. */
	template <typename FunctionType>
	void Rows(int32 High, int32 Each, EParallelForFlags Loops, const FunctionType& Do)
	{
		ParallelFor(FMath::DivideAndRoundUp(High, Each), [&Do, High, Each](int32 B) { Do(B * Each, FMath::Min(High, (B + 1) * Each)); }, Loops | EParallelForFlags::Unbalanced);
	}
}
