#pragma once
// The few words of the engine's that a fine sheet's modelling aside is written in, for the cloud (run.sh): loops, threads
// and futures of the standard library under the engine's names. ParallelFor here notes on which way it was asked to run.
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <thread>
#include <vector>

using int32 = int32_t;
using uint32 = uint32_t;

enum class EParallelForFlags { None = 0, ForceSingleThread = 1, Unbalanced = 2, BackgroundPriority = 4 };
inline EParallelForFlags operator|(EParallelForFlags A, EParallelForFlags B) { return static_cast<EParallelForFlags>(static_cast<int>(A) | static_cast<int>(B)); }

template <typename Signature> class TFunctionRef;
template <typename Ret, typename... Params>
class TFunctionRef<Ret(Params...)>
{
public:
	template <typename Function>
	TFunctionRef(const Function& What) : Of(&What), Call([](const void* Held, Params... Given) -> Ret { return (*static_cast<const Function*>(Held))(Given...); }) {}
	TFunctionRef(const TFunctionRef&) = default;
	Ret operator()(Params... Given) const { return Call(Of, Given...); }

private:
	const void* Of;
	Ret (*Call)(const void*, Params...);
};

/** (the engine's workers, as the test sees them) how often a loop was handed to the engine, and the last word it was given */
inline std::atomic<int32> EngineLoops { 0 };
inline std::atomic<int32> EngineFlags { -1 };
inline void ParallelFor(int32 Num, TFunctionRef<void(int32)> Body, EParallelForFlags Flags = EParallelForFlags::None)
{
	EngineFlags = static_cast<int32>(Flags);
	EngineLoops += Flags == EParallelForFlags::ForceSingleThread ? 0 : 1;
	for (int32 Index = 0; Index < Num; ++Index)
	{
		Body(Index);
	}
}
inline void ParallelFor(int32 Num, TFunctionRef<void(int32)> Body, bool bForceSingleThread, bool = false)
{
	ParallelFor(Num, Body, bForceSingleThread ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None);
}

template <typename Signature> class TUniqueFunction;
template <>
class TUniqueFunction<void()>
{
	struct FHeld { virtual ~FHeld() = default; virtual void Run() = 0; };
	template <typename Function> struct THeld final : FHeld { Function What; explicit THeld(Function&& Given) : What(std::move(Given)) {} void Run() override { What(); } };
	std::unique_ptr<FHeld> Held;

public:
	template <typename Function, typename = std::enable_if_t<!std::is_same_v<std::decay_t<Function>, TUniqueFunction>>>
	TUniqueFunction(Function&& What) : Held(new THeld<std::decay_t<Function>>(std::forward<Function>(What))) {}
	TUniqueFunction(TUniqueFunction&&) = default;
	void operator()() const { Held->Run(); }
};

template <typename Type>
struct TFuture
{
	std::future<Type> Held;
	void Wait() const { Held.wait(); }
};
template <typename Type>
struct TArray : std::vector<Type>
{
	void Add(Type&& What) { this->push_back(std::move(What)); }
};
template <typename Type> std::remove_reference_t<Type>&& MoveTemp(Type&& What) { return static_cast<std::remove_reference_t<Type>&&>(What); }

enum EThreadPriority { TPri_Normal, TPri_Lowest };
enum class EAsyncExecution { ThreadPool };
/** (threads made for a sheet's modelling, and how many of them stand now) */
inline std::atomic<int32> ThreadsMade { 0 };
inline std::atomic<int32> ThreadsNow { 0 };
template <typename Function>
TFuture<void> AsyncThread(Function&& What, uint32 = 0, EThreadPriority Priority = TPri_Normal)
{
	ThreadsMade += Priority == TPri_Lowest ? 1 : 1000; // (never one that isn't at the lowest priority)
	++ThreadsNow;
	auto Promise = std::make_shared<std::promise<void>>();
	TFuture<void> Future { Promise->get_future() };
	std::thread([Promise, Mine = std::make_shared<std::decay_t<Function>>(std::forward<Function>(What))]() mutable
	{
		(*Mine)();
		Mine.reset();
		--ThreadsNow;
		Promise->set_value();
	}).detach();
	return Future;
}
template <typename Function>
TFuture<void> Async(EAsyncExecution, Function&& What)
{
	return { std::async(std::launch::async, [Mine = std::make_shared<std::decay_t<Function>>(std::forward<Function>(What))]() { (*Mine)(); }) };
}
