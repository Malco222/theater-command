#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Async/ParallelFor.h"
#include "Campaign/CampaignTextures.h"
#include "Templates/Function.h"

/**
 * The air battle's long jobs of paint, kept out of the way of the picture.
 *
 * The air battle's ground, its take-off field and the target town are 4 to 16 million texels painted while the opening
 * already plays, and every aircraft type's paint is laid on its skin at the same time. Until 24 December 2026 all of it
 * stood in the engine's own pool of threads, at the background's priority. The draw thread's own small jobs stand in the
 * same pool, and it has two threads for the background:
 *
 *   - Cut in bands of 64 rows, two to a batch, one batch held its thread 0.5 to 1.2 s, and the picture stood still as long
 *     (13 raid logs of the Mac, 23 December). Since then a band is a few milliseconds' work, and each a batch of its own
 *     (EParallelForFlags::Unbalanced: without it the engine would put the small bands together into long batches again).
 *   - That was not all of it. The thread that begins such a loop keeps to it until the last band, whatever the bands, and
 *     the laying of a type's paint has no bands at all (0.2 to 6.9 s): with one of each, both threads are taken. Ten air
 *     logs of 23 and 24 December, the first 15 s of the flyover: 11 stands of the picture, 5.0 s in all, in the 47 s with
 *     such a job running, against 7, 0.6 s in all, in the 103 s without.
 *
 * So the painters have threads of their own now (Aside; AirHands.h, AIR-SCENE.md item 165), at the lowest priority there is,
 * and the pool is left to the engine: two of them, as many as the pool gave, and four while the opening is held behind its
 * black frame (Hurry), when nothing moves that they could be in the way of. The ground was laid 1.2 to 1.4 s after the black
 * had lifted (three raids on Bremen, 24 December), and so changed under the eye; it is meant to lie there by then. Every
 * painter here gives the same bytes whatever the bands and whatever the threads. -TheaterAirPoolPaint: in the engine's pool,
 * as before. -TheaterAirHands=N: N threads in place of two.
 */
namespace AirBands
{
	/** Rows a band (timed off the Mac, 24 December 2026: no band of paint over 14 ms, none of shadow over 9). */
	static constexpr int32 PaintEach = 2;
	static constexpr int32 ShadeEach = 32;

	/** Whether the painters have threads of their own (true but with -TheaterAirPoolPaint). */
	bool OwnHands();
	/** A long job, on the painters' threads, in turn. What Async(EAsyncExecution::ThreadPool, ...) gives back, given back. */
	TFuture<void> Aside(TUniqueFunction<void()> Work);
	/** Step(0) to Step(Count - 1) on this thread and on any of the painters' threads that is free; back when all are done. */
	void Share(int32 Count, TFunctionRef<void(int32)> Step);
	/** More of the painters' threads while the opening is held behind its black frame (true), and as many as at any time after
	 * (false). */
	void Hurry(bool bOn);
	/** As the game closes: the jobs that wait are let go, and it is back once the painters' threads have ended. */
	void GoHome();

	/** How a job of the painters has the smaller copies of its picture made (CampaignTextures::MakeLevels, bAside). */
	inline CampaignTextures::FSpread Spread() { return OwnHands() ? &Share : nullptr; }

	/** Do(Row0, Row1) for every band of Each rows of High; back when all are done. At the background's priority it is the
	 * painters' own threads that do it, at any other the pool's. */
	template <typename FunctionType>
	void Rows(int32 High, int32 Each, EParallelForFlags Loops, const FunctionType& Do)
	{
		const int32 Bands = FMath::DivideAndRoundUp(High, Each);
		const auto Band = [&Do, High, Each](int32 B) { Do(B * Each, FMath::Min(High, (B + 1) * Each)); };
		if (Loops == EParallelForFlags::BackgroundPriority && OwnHands())
		{
			Share(Bands, Band);
			return;
		}
		ParallelFor(Bands, Band, Loops | EParallelForFlags::Unbalanced);
	}
}
