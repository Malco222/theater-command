// The painters' gang of threads (Battle/AirHands.h, AIR-SCENE.md item 165), its cloud test: the class the game uses, with the
// standard library's threads in place of the engine's.
//
// What it checks:
//   1. Jobs: each done once, taken in turn, never more at a time than there are hands; no thread left once they are done.
//   2. Share: every step once, whatever the count and the hands; from a job of the gang while every other hand is busy, it is
//      done all the same (nobody waits for a hand to be free).
//   3. What is begun is finished first: a hand that comes free joins the loop before it takes up a job that waits.
//   4. A hand that comes to a loop after its last step touches nothing of the asker's (run.sh builds it with the address
//      sanitizer and the thread sanitizer too).
//   5. Rest, as the game closes: every job called exactly once, the waiting ones only to let go; a loop's asker comes back;
//      no hand at work afterwards.
//   6. Allow, as the opening's black lifts: more hands take up the jobs that wait at once; with fewer, the ones too many are
//      gone within a step or two, from the middle of a loop too, and every step and job is still done once.
//   7. What the game is after: a stand-in for the engine's pool (two threads, as the Mac's) with the opening's jobs in it, and
//      a frame's small job asked every 16 ms. With the painting in the pool it waits as long as the painting takes; with the
//      painting on the gang it does not. (Sleeps stand for the work, so a busy machine changes nothing.)

#include "Battle/AirHands.h"

#include <chrono>
#include <cstdio>
#include <future>
#include <string>
#include <thread>
#include <vector>

namespace
{
	int Failed = 0;
	void Check(bool bOk, const std::string& What)
	{
		std::printf("  %s %s\n", bOk ? "ok  " : "FAIL", What.c_str());
		Failed += bOk ? 0 : 1;
	}
	std::atomic<int> Started{ 0 };
	void OnThread(std::function<void()> Work)
	{
		++Started;
		std::thread(std::move(Work)).detach();
	}
	void Nap(int Ms) { std::this_thread::sleep_for(std::chrono::milliseconds(Ms)); }
	double MsSince(std::chrono::steady_clock::time_point Then)
	{
		return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Then).count();
	}
	/** Waits until the gang has nobody at work, 20 s at most. */
	bool Home(const AirHands::Gang& Gang)
	{
		for (int Tick = 0; Tick < 20000 && Gang.AtWork() > 0; ++Tick)
		{
			Nap(1);
		}
		return Gang.AtWork() == 0;
	}

	void Jobs()
	{
		std::printf("jobs\n");
		for (int Most = 1; Most <= 4; ++Most)
		{
			AirHands::Gang Gang(Most, OnThread);
			constexpr int Many = 300;
			std::vector<std::atomic<int>> Calls(Many);
			std::atomic<int> Now{ 0 }, Peak{ 0 }, LetGo{ 0 };
			std::mutex Lock;
			std::vector<int> Order;
			for (int Job = 0; Job < Many; ++Job)
			{
				Gang.Do([&, Job](bool bDo)
				{
					const int At = ++Now;
					for (int Was = Peak; At > Was && !Peak.compare_exchange_weak(Was, At);) {}
					LetGo += bDo ? 0 : 1;
					++Calls[static_cast<size_t>(Job)];
					{
						std::lock_guard<std::mutex> Held(Lock);
						Order.push_back(Job);
					}
					std::this_thread::sleep_for(std::chrono::microseconds(50));
					--Now;
				});
			}
			const bool bHome = Home(Gang);
			bool bOnce = true;
			for (const std::atomic<int>& Each : Calls)
			{
				bOnce = bOnce && Each == 1;
			}
			bool bInTurn = true;
			for (size_t K = 0; K < Order.size(); ++K)
			{
				// (begun in turn; two begun together may write themselves down the other way round)
				bInTurn = bInTurn && std::abs(Order[K] - static_cast<int>(K)) < 2 * Most;
			}
			Check(bHome && bOnce && LetGo == 0, std::to_string(Many) + " jobs, " + std::to_string(Most) + " hands: each done once, everybody home");
			Check(Peak <= Most, "never more than " + std::to_string(Most) + " at a time (" + std::to_string(Peak) + ")");
			Check(bInTurn && (Most > 1 || std::is_sorted(Order.begin(), Order.end())), "taken in turn");
		}
	}

	void Loops()
	{
		std::printf("loops\n");
		for (int Most = 1; Most <= 4; ++Most)
		{
			AirHands::Gang Gang(Most, OnThread);
			bool bOnce = true;
			for (const int Count : { 0, 1, 2, 3, 7, 64, 2048 })
			{
				for (int Round = 0; Round < 20; ++Round)
				{
					// (the steps' own store lives only as long as the asker: a late hand must not touch it)
					std::vector<std::atomic<int>> Did(static_cast<size_t>(Count));
					Gang.Share(Count, [&Did](int K) { ++Did[static_cast<size_t>(K)]; });
					for (const std::atomic<int>& Each : Did)
					{
						bOnce = bOnce && Each == 1;
					}
				}
			}
			Check(bOnce, "every step once, 0 to 2,048 steps, " + std::to_string(Most) + " hands");
			Check(Home(Gang), "everybody home");
		}
		{
			// Every hand holds a job, and every job shares out a loop: all done, though no hand is ever free to help.
			constexpr int Most = 2;
			AirHands::Gang Gang(Most, OnThread);
			std::atomic<int> Steps{ 0 };
			std::vector<std::future<void>> All;
			for (int Job = 0; Job < 40; ++Job)
			{
				const std::shared_ptr<std::promise<void>> Told = std::make_shared<std::promise<void>>();
				All.push_back(Told->get_future());
				Gang.Do([&Gang, &Steps, Told](bool)
				{
					for (int Loop = 0; Loop < 5; ++Loop)
					{
						Gang.Share(33, [&Steps](int) { ++Steps; });
					}
					Told->set_value();
				});
			}
			bool bAll = true;
			for (std::future<void>& Each : All)
			{
				bAll = bAll && Each.wait_for(std::chrono::seconds(20)) == std::future_status::ready;
			}
			Check(bAll && Steps == 40 * 5 * 33, "40 jobs of 5 loops each on 2 hands: none waits for a hand");
			Check(Home(Gang), "everybody home");
		}
		{
			// Two hands: one works at a loop, the other is busy; another job waits. The one that comes free joins the loop.
			AirHands::Gang Gang(2, OnThread);
			std::promise<void> LetGo;
			const std::shared_future<void> Busy = LetGo.get_future().share();
			std::atomic<int> StepsWhenBegun{ -1 }, Steps{ 0 };
			Gang.Do([Busy](bool) { Busy.wait(); });
			Gang.Do([&](bool)
			{
				Gang.Share(60, [&](int K)
				{
					if (K == 5)
					{
						LetGo.set_value();
					}
					Nap(2);
					++Steps;
				});
			});
			Gang.Do([&](bool) { StepsWhenBegun = Steps.load(); });
			Check(Home(Gang) && Steps == 60 && StepsWhenBegun >= 58, "the loop begun is finished before the job that waits is taken up (at step " + std::to_string(StepsWhenBegun) + " of 60)");
		}
	}

	void Closing()
	{
		std::printf("closing\n");
		bool bCalled = true, bNobody = true, bBack = true;
		int LetGo = 0, Done = 0;
		for (int Round = 0; Round < 30; ++Round)
		{
			AirHands::Gang Gang(2, OnThread);
			constexpr int Many = 20;
			std::vector<std::atomic<int>> Did(Many), Dropped(Many);
			std::atomic<int> Back{ 0 };
			for (int Job = 0; Job < Many; ++Job)
			{
				Gang.Do([&, Job](bool bDo)
				{
					++(bDo ? Did : Dropped)[static_cast<size_t>(Job)];
					if (bDo)
					{
						Gang.Share(200, [](int) { std::this_thread::sleep_for(std::chrono::microseconds(20)); });
						++Back;
					}
				});
			}
			Nap(Round % 7);
			Gang.Rest();
			bNobody = bNobody && Gang.AtWork() == 0;
			int Began = 0;
			for (size_t Job = 0; Job < Many; ++Job)
			{
				bCalled = bCalled && Did[Job] + Dropped[Job] == 1;
				Began += Did[Job];
				LetGo += Dropped[Job];
			}
			Done += Began;
			bBack = bBack && Back == Began;
		}
		Check(bCalled, "every job called exactly once (" + std::to_string(Done) + " done, " + std::to_string(LetGo) + " let go in 30 closings)");
		Check(bBack, "every loop's asker came back");
		Check(bNobody && LetGo > 0, "nobody at work once Rest is back");
	}

	void Allowing()
	{
		std::printf("more hands and fewer\n");
		{
			AirHands::Gang Gang(1, OnThread);
			std::atomic<int> Now{ 0 }, Peak{ 0 }, Done{ 0 };
			for (int Job = 0; Job < 40; ++Job)
			{
				Gang.Do([&](bool)
				{
					const int At = ++Now;
					for (int Was = Peak; At > Was && !Peak.compare_exchange_weak(Was, At);) {}
					Nap(3);
					--Now;
					++Done;
				});
			}
			Nap(5);
			const int Before = Peak;
			Gang.Allow(4);
			Nap(12);
			Check(Before == 1 && Peak == 4, "one at a time, then four at once (" + std::to_string(Before) + ", " + std::to_string(Peak) + ")");
			Check(Home(Gang) && Done == 40, "all 40 jobs done");
		}
		{
			// (four at one loop of 5 ms steps; two allowed from step 20 on)
			AirHands::Gang Gang(4, OnThread);
			std::vector<std::atomic<int>> Did(200);
			std::atomic<int> Now{ 0 }, PeakBefore{ 0 }, PeakAfter{ 0 };
			std::promise<void> Told;
			Gang.Do([&](bool)
			{
				Gang.Share(200, [&](int K)
				{
					const int At = ++Now;
					// (a step or two for those too many to be gone)
					std::atomic<int>& Peak = K < 20 ? PeakBefore : PeakAfter;
					if (K < 20 || K >= 32)
					{
						for (int Was = Peak; At > Was && !Peak.compare_exchange_weak(Was, At);) {}
					}
					if (K == 20)
					{
						Gang.Allow(2);
					}
					Nap(5);
					++Did[static_cast<size_t>(K)];
					--Now;
				});
				Told.set_value();
			});
			Told.get_future().wait();
			bool bOnce = true;
			for (const std::atomic<int>& Each : Did)
			{
				bOnce = bOnce && Each == 1;
			}
			Check(PeakBefore >= 3 && PeakAfter == 2, "a loop on four hands goes on with two (" + std::to_string(PeakBefore) + ", " + std::to_string(PeakAfter) + ")");
			Check(bOnce && Home(Gang), "every step once, everybody home");
		}
		{
			// (up and down as fast as it goes, with jobs and loops all the while)
			AirHands::Gang Gang(2, OnThread);
			std::atomic<int> Steps{ 0 }, Done{ 0 };
			for (int Turn = 0; Turn < 400; ++Turn)
			{
				Gang.Do([&](bool)
				{
					Gang.Share(17, [&](int) { ++Steps; });
					++Done;
				});
				Gang.Allow(1 + Turn % 4);
			}
			Check(Home(Gang) && Done == 400 && Steps == 400 * 17, "400 jobs of a loop each while the number changes 400 times");
		}
	}

	/** The engine's pool as the opening meets it: Threads threads, first come first served, none ever given back early. */
	class Pool
	{
	public:
		explicit Pool(int Threads)
		{
			for (int K = 0; K < Threads; ++K)
			{
				All.emplace_back([this]()
				{
					for (;;)
					{
						std::function<void()> Next;
						{
							std::unique_lock<std::mutex> Held(Lock);
							More.wait(Held, [this]() { return bEnd || !Jobs.empty(); });
							if (Jobs.empty())
							{
								return;
							}
							Next = std::move(Jobs.front());
							Jobs.pop_front();
						}
						Next();
					}
				});
			}
		}
		~Pool()
		{
			{
				std::lock_guard<std::mutex> Held(Lock);
				bEnd = true;
			}
			More.notify_all();
			for (std::thread& Each : All)
			{
				Each.join();
			}
		}
		void Do(std::function<void()> Job)
		{
			{
				std::lock_guard<std::mutex> Held(Lock);
				Jobs.push_back(std::move(Job));
			}
			More.notify_one();
		}

	private:
		std::mutex Lock;
		std::condition_variable More;
		std::deque<std::function<void()>> Jobs;
		std::vector<std::thread> All;
		bool bEnd = false;
	};

	/** The longest wait, ms, of a frame's small job (1 ms, asked every 16 ms for 800 ms) while a town is painted in bands of
	 * 5 ms and a type's paint is laid in one piece of 500 ms, 100 ms after the town was begun. */
	double LongestWait(bool bOwnHands)
	{
		AirHands::Gang Gang(2, OnThread);
		Pool Engine(2);
		std::atomic<int> Open{ 2 };
		const auto Aside = [&](std::function<void()> Work)
		{
			if (bOwnHands)
			{
				Gang.Do([Work = std::move(Work)](bool) { Work(); });
			}
			else
			{
				Engine.Do(std::move(Work));
			}
		};
		Aside([&]()
		{
			// (the thread that begins the engine's loop keeps to it to the end: 120 bands of 5 ms)
			for (int Band = 0; Band < 120; ++Band)
			{
				Nap(5);
			}
			--Open;
		});
		double Longest = 0.0;
		for (int Frame = 0; Frame < 50; ++Frame)
		{
			if (Frame == 6)
			{
				Aside([&]() { Nap(500); --Open; });
			}
			const auto Asked = std::chrono::steady_clock::now();
			const std::shared_ptr<std::promise<void>> Told = std::make_shared<std::promise<void>>();
			std::future<void> Done = Told->get_future();
			Engine.Do([Told]() { Nap(1); Told->set_value(); });
			Done.wait();
			const double Took = MsSince(Asked);
			Longest = std::max(Longest, Took);
			if (Took < 16.0)
			{
				Nap(static_cast<int>(16.0 - Took));
			}
		}
		while (Open > 0)
		{
			Nap(1);
		}
		Home(Gang);
		return Longest;
	}

	void Frames()
	{
		std::printf("a frame's small job beside the painting\n");
		const double Pooled = LongestWait(false), Own = LongestWait(true);
		std::printf("       the longest wait: %.0f ms with the painting in the pool, %.0f ms with it on the gang\n", Pooled, Own);
		Check(Pooled > 300.0, "in the engine's pool the picture stands while both threads paint");
		Check(Own < 0.25 * Pooled, "with the painters' own threads it does not");
	}
}

int main()
{
	Jobs();
	Loops();
	Closing();
	Allowing();
	Frames();
	std::printf("%s\n", Failed == 0 ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED");
	return Failed == 0 ? 0 : 1;
}
