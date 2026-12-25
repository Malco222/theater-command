#pragma once

// A fine sheet's own helpers (tc.Speed.QuietModel 5; speed thread, 25 December 2026). Plain C++ and nothing of the
// engine's, so that the cloud checks it with real threads: Tools/sheet_crew/run.sh.
//
// Why. The loops of a fine sheet's modelling are spread over the engine's workers, of which the MacBook Air has four, and
// two sheets are modelled at a time: for one to three seconds every worker is at the ground. The draw thread hands the same
// workers small jobs of its own as new things come into the picture, and waits for them. So the picture stood still until
// the sheets were done (58 stops of 0.4 to 3.2 s in the logs of 24 December, each inside a sheet's seconds). A crew is the
// sheet's own: threads of the lowest priority that take rows of its loops beside the thread that models it and touch none
// of the engine's workers. The same rows, each worked out once, so the same ground to the byte.
//
//   a helper's thread:   Crew.Serve();                    from its first loop to Close
//   the sheet's thread:  Crew.Do(Num, &Body, &Row);       as often as it has a loop; back when every row is done
//                        Crew.Close();                    then wait for the threads, then let the crew go
//
// The sheet's thread takes rows as the helpers do and never waits for one that has not come: a helper that wakes when the
// rows are gone stays out of that loop. It waits only for the rows that others have in hand.

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>

namespace TheaterSheetCrew
{
	class FCrew
	{
	public:
		/** How one row is worked: the loop's body, as Do was given it, and the row's number. */
		using FRow = void (*)(const void* Body, int32_t Index);

		FCrew() = default;
		FCrew(const FCrew&) = delete;
		FCrew& operator=(const FCrew&) = delete;

		/** (The sheet's thread, one loop at a time.) Every row from 0 to Num once, on this thread and on whoever serves. */
		void Do(int32_t HowMany, const void* TheBody, FRow TheRow)
		{
			if (HowMany <= 0)
			{
				return;
			}
			{
				const std::lock_guard<std::mutex> Lock(Guard);
				Num = HowMany;
				Body = TheBody;
				Row = TheRow;
				Next.store(0, std::memory_order_relaxed);
				bOpen = true;
				++Loop;
			}
			Called.notify_all();
			Take(HowMany, TheBody, TheRow);
			std::unique_lock<std::mutex> Lock(Guard);
			bOpen = false; // (whoever has not come by now need not: every row is taken)
			Ended.wait(Lock, [this]() { return AtWork == 0; });
		}

		/** (A helper's thread.) Its whole life: rows of one loop after another, until Close. */
		void Serve()
		{
			uint64_t Seen = 0;
			std::unique_lock<std::mutex> Lock(Guard);
			for (;;)
			{
				Called.wait(Lock, [this, &Seen]() { return bClosed || (bOpen && Loop != Seen); });
				if (bClosed)
				{
					return;
				}
				Seen = Loop;
				++AtWork;
				const int32_t HowMany = Num;
				const void* const TheBody = Body;
				const FRow TheRow = Row;
				Lock.unlock();
				Take(HowMany, TheBody, TheRow);
				Lock.lock();
				if (--AtWork == 0)
				{
					Ended.notify_one();
				}
			}
		}

		/** (The sheet's thread, after its last loop.) The helpers go home. The crew must outlive their threads. */
		void Close()
		{
			{
				const std::lock_guard<std::mutex> Lock(Guard);
				bClosed = true;
			}
			Called.notify_all();
		}

	private:
		void Take(int32_t HowMany, const void* TheBody, FRow TheRow)
		{
			for (int32_t Index = Next.fetch_add(1, std::memory_order_relaxed); Index < HowMany; Index = Next.fetch_add(1, std::memory_order_relaxed))
			{
				TheRow(TheBody, Index);
			}
		}

		std::mutex Guard;
		std::condition_variable Called, Ended;
		std::atomic<int32_t> Next { 0 };
		int32_t Num = 0;
		const void* Body = nullptr;
		FRow Row = nullptr;
		uint64_t Loop = 0; // (which loop is open, so that a helper comes to each once)
		int32_t AtWork = 0; // (helpers with a row of it in hand)
		bool bOpen = false;
		bool bClosed = false;
	};
}
