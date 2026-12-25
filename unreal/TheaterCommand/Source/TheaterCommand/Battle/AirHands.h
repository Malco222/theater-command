#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <utility>

/**
 * A small gang of threads for long jobs, apart from everybody else's (plain C++, tested off Unreal: Tools/air_hands).
 *
 * The air battle paints its ground, its take-off field, the target town and every aircraft's paint while the opening is
 * already on the screen: jobs of a third of a second to seven seconds each. In the engine's own pool they stand among the
 * small jobs that the picture waits for, as moving vans parked in the fire station's drive: the engines are out in no time,
 * but only once a van has left. The gang is a yard of their own (AirBands::Aside, AIR-SCENE.md item 165).
 *
 * The jobs are taken in turn by at most so many hands, and how many may change at any time (Allow). A hand is a thread that
 * is started when there is work and ends when there is none, so nothing is left standing about between two battles. A job that goes over many small steps shares them
 * out (Share): the thread that asks works through them itself, and any hand that is free joins in, before it takes up a new
 * job. Nobody ever waits for a hand to become free, so a job may share its steps while every other hand is busy.
 */
namespace AirHands
{
	class Gang
	{
	public:
		/** A job. It is called once, always: with true, to be done; with false (Rest), only to let go of what it holds. */
		using Job = std::function<void(bool)>;
		/** Starts a thread that runs what it is given and ends. */
		using Starter = std::function<void(std::function<void()>)>;

		Gang(int InMost, Starter InStart) : Most(std::max(1, InMost)), Start(std::move(InStart)) {}
		~Gang() { Rest(); }
		Gang(const Gang&) = delete;
		Gang& operator=(const Gang&) = delete;

		/** A job for the next free hand, after those already waiting. */
		void Do(Job Work)
		{
			int Called = 0;
			{
				std::lock_guard<std::mutex> Held(Lock);
				Waiting.push_back(std::move(Work));
				Called = Call(1);
			}
			Send(Called);
		}

		/** At most InMost hands from here on. More: started for the jobs that wait. Fewer: the ones too many end after the job, or
		 * the step of another's loop, that they are at; a job of their own they finish. */
		void Allow(int InMost)
		{
			int Called = 0;
			{
				std::lock_guard<std::mutex> Held(Lock);
				Most = std::max(1, InMost);
				Called = Call(static_cast<int>(Waiting.size()));
			}
			Send(Called);
		}

		/** Step(0) to Step(Count - 1), each once, in no order, on this thread and on any free hands; back when all are done. */
		void Share(int Count, const std::function<void(int)>& Step)
		{
			if (Count <= 0)
			{
				return;
			}
			const std::shared_ptr<Loop> All = std::make_shared<Loop>(Count, Step);
			const int Helpers = std::min(Most.load(), Count) - 1;
			if (Helpers > 0)
			{
				int Called = 0;
				{
					std::lock_guard<std::mutex> Held(Lock);
					for (int Helper = 0; Helper < Helpers; ++Helper)
					{
						// (before the jobs that wait: what is begun is finished first)
						Waiting.push_front([All, this](bool bDo) { if (bDo) { All->Work([this]() { return TooMany(); }, bRest); } });
					}
					Called = Call(Helpers);
				}
				Send(Called);
			}
			All->Work([]() { return false; }, bRest);
			All->Wait();
		}

		/** No more work: the jobs that wait let go, a loop's steps still to do are passed over, and it is back once the last hand
		 * has ended. (As the game closes: what a job was making is never looked at again.) */
		void Rest()
		{
			bRest = true;
			std::unique_lock<std::mutex> Held(Lock);
			AllHome.wait(Held, [this]() { return Working == 0; });
		}

		/** The hands at work now, and the most there may be. */
		int AtWork() const { return Working; }
		int MostHands() const { return Most; }

	private:
		/** The steps of one Share. A hand that comes late finds none left, and must not touch Step: the asker may be gone. */
		struct Loop
		{
			Loop(int InCount, const std::function<void(int)>& InStep) : Count(InCount), Step(&InStep) {}
			/** bLeave, asked before each step: whether this hand has to go. bPass: the steps are passed over. */
			template <typename LeaveType>
			void Work(const LeaveType& bLeave, const std::atomic<bool>& bPass)
			{
				int Mine = 0;
				while (!bLeave())
				{
					const int K = Next.fetch_add(1);
					if (K >= Count)
					{
						break;
					}
					if (!bPass)
					{
						(*Step)(K);
					}
					++Mine;
				}
				if (Mine > 0)
				{
					std::lock_guard<std::mutex> Held(Gate);
					Done += Mine;
					if (Done == Count)
					{
						AllDone.notify_all();
					}
				}
			}
			void Wait()
			{
				std::unique_lock<std::mutex> Held(Gate);
				AllDone.wait(Held, [this]() { return Done == Count; });
			}
			const int Count;
			const std::function<void(int)>* const Step;
			std::atomic<int> Next{ 0 };
			std::mutex Gate;
			std::condition_variable AllDone;
			int Done = 0;
		};

		/** (Lock held) How many more hands to start for New more jobs: each is counted as at work from here on. */
		int Call(int New)
		{
			const int More = std::max(0, std::min(New, Most - Working));
			Working += More;
			return More;
		}
		void Send(int Hands)
		{
			for (int Hand = 0; Hand < Hands; ++Hand)
			{
				Start([this]() { Work(); });
			}
		}
		/** Whether this hand is one too many (Allow); one that is told so goes home (Work). */
		bool TooMany()
		{
			if (Working <= Most)
			{
				return false;
			}
			std::lock_guard<std::mutex> Held(Lock);
			if (Working - Leaving <= Most)
			{
				return false;
			}
			++Leaving;
			return true;
		}
		/** A hand's whole day. */
		void Work()
		{
			for (;;)
			{
				Job Next;
				{
					std::lock_guard<std::mutex> Held(Lock);
					const bool bTooMany = Leaving > 0 || Working > Most;
					Leaving -= Leaving > 0 ? 1 : 0;
					if (Waiting.empty() || bTooMany)
					{
						--Working;
						if (Working == 0)
						{
							AllHome.notify_all();
						}
						return;
					}
					Next = std::move(Waiting.front());
					Waiting.pop_front();
				}
				Next(!bRest);
			}
		}

		std::atomic<int> Most;
		const Starter Start;
		std::mutex Lock;
		std::condition_variable AllHome;
		std::deque<Job> Waiting;
		std::atomic<int> Working{ 0 };
		/** Hands told to go (TooMany) and not yet gone: Working still counts them. */
		int Leaving = 0;
		std::atomic<bool> bRest{ false };
	};
}
