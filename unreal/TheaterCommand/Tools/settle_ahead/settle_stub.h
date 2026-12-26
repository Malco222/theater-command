#pragma once

// What a land battle's settling of its torn ground asks of Unreal beyond Tools/quick_field/laid_stub.h: work given to
// another core, and word of when it is done. Names only, no engine code. Not for the game.

#include "../quick_field/laid_stub.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>

/** Three workers, and a wait before each job, for the piece it works on to be torn again meanwhile. */
class StubPool
{
public:
	static StubPool& Get() { static StubPool One; return One; }
	std::atomic<int> WaitMs{ 0 }, Asked{ 0 }, Running{ 0 }, MostAtOnce{ 0 };
	void Give(std::function<void()> Job)
	{
		++Asked;
		{
			std::lock_guard<std::mutex> Hold(Lock);
			Jobs.push_back(std::move(Job));
		}
		Bell.notify_one();
	}
	/** Until nothing is asked for or worked on any more. */
	void Drain()
	{
		std::unique_lock<std::mutex> Hold(Lock);
		Quiet.wait(Hold, [this]() { return Jobs.empty() && Running == 0; });
	}

private:
	StubPool()
	{
		for (int K = 0; K < 3; ++K)
		{
			Workers.emplace_back([this]() {
				for (;;)
				{
					std::function<void()> Job;
					{
						std::unique_lock<std::mutex> Hold(Lock);
						Bell.wait(Hold, [this]() { return bEnds || !Jobs.empty(); });
						if (Jobs.empty()) return;
						Job = std::move(Jobs.front());
						Jobs.pop_front();
						MostAtOnce = std::max(MostAtOnce.load(), ++Running);
					}
					if (WaitMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(WaitMs.load()));
					Job();
					Job = nullptr; // (the worker's hold on the piece, let go as the engine lets it go)
					{
						std::lock_guard<std::mutex> Hold(Lock);
						--Running;
					}
					Quiet.notify_all();
				}
			});
		}
	}
	~StubPool()
	{
		{
			std::lock_guard<std::mutex> Hold(Lock);
			bEnds = true;
		}
		Bell.notify_all();
		for (std::thread& One : Workers) One.join();
	}
	std::mutex Lock;
	std::condition_variable Bell, Quiet;
	std::deque<std::function<void()>> Jobs;
	bool bEnds = false;
	std::vector<std::thread> Workers;
};

/** (of nothing: only whether it is done) */
template <class T> class TFuture
{
public:
	std::shared_ptr<std::atomic<bool>> bDone;
	bool IsValid() const { return bDone != nullptr; }
	bool IsReady() const { return bDone && bDone->load(); }
};
enum class EAsyncExecution { TaskGraph, Thread, ThreadPool };
template <class F> TFuture<void> Async(EAsyncExecution How, F&& Work)
{
	check(How == EAsyncExecution::ThreadPool && IsInGameThread());
	TFuture<void> Out;
	Out.bDone = std::make_shared<std::atomic<bool>>(false);
	StubPool::Get().Give([Do = std::make_shared<std::decay_t<F>>(std::forward<F>(Work)), Done = Out.bDone]() { (*Do)(); Done->store(true); });
	return Out;
}
