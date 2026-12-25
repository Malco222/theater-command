// A fine sheet's own helpers (tc.Speed.QuietModel 5), checked with real threads: run.sh. The crew itself is
// Campaign/SheetCrew.h; the game's use of it (which loop goes to whom, what stands when the sheet is done) is cut out of
// Campaign/TheaterSpeed.h and .cpp as it stands and compiled here on stub.h's few words of the engine's.
#include "stub.h"

#include "Campaign/SheetCrew.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <set>

namespace TheaterSpeed
{
#include "cut_speed_h.inl" // (FQuietModelling, FModelLoop, ModelLoop, ParallelFor, ModelAside as TheaterSpeed.h declares them)
}
namespace
{
#include "cut_speed_locals.inl" // (QuietHere, CrewHere)
}
namespace TheaterSpeed
{
#include "cut_speed_cpp.inl" // (and as TheaterSpeed.cpp has them)
}

namespace
{
	int Passed = 0, Failed = 0;
	void Check(bool bGood, const char* What)
	{
		(bGood ? Passed : Failed) += 1;
		if (!bGood)
		{
			std::printf("FAILED: %s\n", What);
		}
	}

	/** A loop's body as the crew takes it. */
	template <typename Function>
	void Crowd(TheaterSheetCrew::FCrew& Crew, int32 Num, const Function& Body)
	{
		Crew.Do(Num, &Body, [](const void* Loop, int32_t Index) { (*static_cast<const Function*>(Loop))(Index); });
	}

	/** A sheet of heights smoothed and shaded, loop after loop, each reading the one before: what a sheet's modelling is made of. */
	std::vector<float> Ground(int32 Wide, int32 High, int32 Passes)
	{
		std::vector<float> Now(static_cast<size_t>(Wide) * High), Before;
		ParallelFor(High, [&](int32 J)
		{
			for (int32 I = 0; I < Wide; ++I)
			{
				Now[J * Wide + I] = static_cast<float>((I * 7919 + J * 104729) % 1000) * 0.01f;
			}
		}, TheaterSpeed::ModelLoop());
		for (int32 Pass = 0; Pass < Passes; ++Pass)
		{
			Before = Now;
			ParallelFor(High, [&](int32 J)
			{
				for (int32 I = 0; I < Wide; ++I)
				{
					const int32 Up = J > 0 ? J - 1 : 0, Down = J + 1 < High ? J + 1 : J, Left = I > 0 ? I - 1 : 0, Right = I + 1 < Wide ? I + 1 : I;
					Now[J * Wide + I] = (Before[J * Wide + I] * 4.0f + Before[Up * Wide + I] + Before[Down * Wide + I] + Before[J * Wide + Left] + Before[J * Wide + Right]) / 8.0f;
				}
			}, TheaterSpeed::ModelLoop(EParallelForFlags::BackgroundPriority | EParallelForFlags::Unbalanced));
		}
		return Now;
	}
}

int main()
{
	using namespace std::chrono_literals;
	// 1. Every row once, whatever the hands, the rows and their weight.
	for (int32 Hands = 0; Hands <= 6; ++Hands)
	{
		TheaterSheetCrew::FCrew Crew;
		std::vector<std::thread> Threads;
		for (int32 Hand = 0; Hand < Hands; ++Hand)
		{
			Threads.emplace_back([&Crew]() { Crew.Serve(); });
		}
		bool bOnce = true;
		for (int32 Loop = 0; Loop < 400; ++Loop)
		{
			const int32 Num = Loop % 7 == 0 ? Loop % 3 : 1 + (Loop * 37) % 300;
			std::vector<int32> Times(Num + 1, 0); // (plain numbers: two hands at one row would be seen by the thread sanitizer too)
			Crowd(Crew, Num, [&](int32 Row) { Times[Row] += 1; });
			for (int32 Row = 0; Row < Num; ++Row)
			{
				bOnce &= Times[Row] == 1;
			}
			bOnce &= Times[Num] == 0;
		}
		Crew.Close();
		for (std::thread& Thread : Threads)
		{
			Thread.join();
		}
		Check(bOnce, "every row of every loop is worked out once");
	}
	{
		// 2. The helpers do help: two rows that wait for each other can only end with two hands at them.
		TheaterSheetCrew::FCrew Crew;
		std::thread Helper([&Crew]() { Crew.Serve(); });
		std::atomic<int32> Here { 0 };
		Crowd(Crew, 2, [&](int32) { ++Here; while (Here < 2) { std::this_thread::yield(); } });
		Check(Here == 2, "a helper shares a loop with the sheet's own thread");
		// 3. One that has not come is not waited for: this helper is held in another loop's place until the loop is over.
		Crew.Close();
		Helper.join();
		TheaterSheetCrew::FCrew Slow;
		std::atomic<bool> bLet { false };
		std::thread Late([&]() { while (!bLet) { std::this_thread::sleep_for(1ms); } Slow.Serve(); });
		int32 Rows = 0;
		Crowd(Slow, 100, [&](int32) { ++Rows; });
		Check(Rows == 100 && !bLet, "a loop does not wait for a helper that has not come");
		Slow.Close();
		bLet = true;
		Late.join();
		Check(true, "a helper that comes after the last loop goes home");
	}
	// 4. The game's own way: the same ground whichever way it is modelled, and who was at it.
	const std::vector<float> AsEver = Ground(620, 383, 6);
	for (int32 How = 0; How <= 5; ++How)
	{
		EngineLoops = 0;
		ThreadsMade = 0;
		std::vector<float> Made;
		int32 Asked = -1;
		TFuture<void> Done = TheaterSpeed::ModelAside(How, [&Made, &Asked, How]()
		{
			const TheaterSpeed::FQuietModelling Quiet(How);
			Made = Ground(620, 383, 6);
			Asked = EngineFlags;
		}, How == 5 ? 2 : 0);
		Done.Wait();
		Check(Made.size() == AsEver.size() && std::memcmp(Made.data(), AsEver.data(), Made.size() * sizeof(float)) == 0, "the same ground to the byte");
		Check((EngineLoops == 0) == (How != 0 && How != 2), "0 and 2 hand their loops to the engine's workers, the others none");
		Check(ThreadsMade == (How == 5 ? 3 : How >= 3 ? 1 : 0), "5 has a thread and two helpers of the lowest priority, 3 and 4 a thread, the others none");
		Check(How != 0 || Asked == static_cast<int32>(EParallelForFlags::BackgroundPriority | EParallelForFlags::Unbalanced), "0 leaves a loop its own word, as before");
	}
	{
		// 5. A sheet's helpers are gone when its future says that it is done; two sheets at a time keep to themselves.
		std::vector<float> One, Two;
		TFuture<void> A = TheaterSpeed::ModelAside(5, [&One]() { const TheaterSpeed::FQuietModelling Quiet(5); One = Ground(620, 383, 6); }, 2);
		TFuture<void> B = TheaterSpeed::ModelAside(5, [&Two]() { const TheaterSpeed::FQuietModelling Quiet(5); Two = Ground(620, 383, 6); }, 2);
		A.Wait();
		B.Wait();
		Check(One == AsEver && Two == AsEver, "two sheets at a time come out as one alone");
		Check(ThreadsNow == 0, "no thread of a sheet's is left when it is done");
	}
	{
		// 6. With 5, both hands are at a loop, and a loop met inside a row runs where it is met.
		std::atomic<int32> Inner { 0 }, Strayed { 0 };
		std::mutex Guard;
		std::set<std::thread::id> Seen;
		EngineLoops = 0;
		TheaterSpeed::ModelAside(5, [&]()
		{
			const TheaterSpeed::FQuietModelling Quiet(5);
			std::atomic<int32> Here { 0 };
			ParallelFor(12, [&](int32 Row)
			{
				if (Row < 3)
				{
					++Here;
					while (Here < 3) { std::this_thread::yield(); } // (the sheet's thread and both helpers)
				}
				{
					const std::lock_guard<std::mutex> Lock(Guard);
					Seen.insert(std::this_thread::get_id());
				}
				const std::thread::id Me = std::this_thread::get_id();
				ParallelFor(50, [&](int32) { ++Inner; Strayed += std::this_thread::get_id() == Me ? 0 : 1; }, TheaterSpeed::ModelLoop());
			}, TheaterSpeed::ModelLoop());
			ParallelFor(8, [&](int32) { ++Inner; }, TheaterSpeed::ModelLoop());
		}, 2).Wait();
		Check(Seen.size() == 3, "the sheet's thread and both helpers take rows");
		Check(Inner == 608 && Strayed == 0 && EngineLoops == 0, "a loop inside a row runs on that row's thread, and the crew takes the next loop again");
	}
	{
		// 7. 5 with no helpers is 3; and a thread that models nothing spreads its loops as ever.
		EngineLoops = 0;
		std::vector<float> Made;
		TheaterSpeed::ModelAside(5, [&Made]() { const TheaterSpeed::FQuietModelling Quiet(5); Made = Ground(620, 383, 6); }, 0).Wait();
		Check(Made == AsEver && EngineLoops == 0, "5 with no helpers keeps the loops on the sheet's thread");
		Check(TheaterSpeed::ModelLoop().Flags == EParallelForFlags::None && !TheaterSpeed::ModelLoop().Crew, "elsewhere a loop spreads as ever");
	}
	std::printf("%d checks passed, %d failed\n", Passed, Failed);
	return Failed == 0 ? 0 : 1;
}
