#pragma once
// More hand-written stand-ins for Tools/continue_ahead/run.sh, on top of Tools/rules_ahead/shim: shared pointers, a
// thread of its own with a future, the little of JSON that the saved war's reading asks for, and the speed log's
// jobs. Nothing of Epic's: each is the smallest thing that does what the game's text asks of the name.
#include "CoreMinimal.h"
#include <atomic>
#include <functional>
#include <future>
#include <thread>

namespace ESPMode { enum Type { NotThreadSafe, ThreadSafe }; }
template <class T, ESPMode::Type Mode = ESPMode::ThreadSafe> struct TSharedRef;
template <class T, ESPMode::Type Mode = ESPMode::ThreadSafe> struct TSharedPtr
{
	std::shared_ptr<T> P;
	TSharedPtr() {}
	TSharedPtr(std::nullptr_t) {}
	explicit TSharedPtr(std::shared_ptr<T> In) : P(std::move(In)) {}
	TSharedPtr(const TSharedRef<T, Mode>& Ref) : P(Ref.P) {}
	bool IsValid() const { return static_cast<bool>(P); }
	T* operator->() const { return P.get(); }
	T& operator*() const { return *P; }
	T* Get() const { return P.get(); }
	void Reset() { P.reset(); }
	TSharedRef<T, Mode> ToSharedRef() const { return TSharedRef<T, Mode>(P); }
};
template <class T, ESPMode::Type Mode> struct TSharedRef
{
	std::shared_ptr<T> P;
	explicit TSharedRef(std::shared_ptr<T> In) : P(std::move(In)) {}
	T* operator->() const { return P.get(); }
	T& operator*() const { return *P; }
};
template <class T, ESPMode::Type Mode = ESPMode::ThreadSafe, class... A> TSharedRef<T, Mode> MakeShared(A&&... Args)
{
	return TSharedRef<T, Mode>(std::make_shared<T>(std::forward<A>(Args)...));
}

/** As the engine's in what is asked of it here: nothing waits when one is let go, only Wait waits. */
template <class T> struct TFuture
{
	std::shared_future<T> F;
	TFuture() {}
	explicit TFuture(std::shared_future<T> In) : F(std::move(In)) {}
	bool IsValid() const { return F.valid(); }
	void Wait() const { F.wait(); }
};
/** How many threads AsyncThread has begun, and how many of them have not ended. */
extern std::atomic<int32> GThreadsBegun, GThreadsRunning;
template <class Fn> TFuture<void> AsyncThread(Fn&& Work, uint32 = 0)
{
	auto Done = std::make_shared<std::promise<void>>();
	TFuture<void> Out(Done->get_future().share());
	++GThreadsBegun;
	++GThreadsRunning;
	std::thread([Done, Mine = std::forward<Fn>(Work)]() mutable
	{
		Mine();
		--GThreadsRunning;
		Done->set_value();
	}).detach();
	return Out;
}

// ---- JSON: whether a text is one object, and its own strings and yes-or-noes
struct FJsonObject
{
	std::map<std::string, std::string> Strings;
	std::map<std::string, bool> Bools;
	std::string Whole; // (the text it was read from: the proof sets the picture the game took against another)
	bool TryGetStringField(const TCHAR* Name, FString& Out) const
	{
		const auto Found = Strings.find(Name);
		if (Found == Strings.end()) { return false; }
		Out = FString(Found->second);
		return true;
	}
	bool TryGetBoolField(const TCHAR* Name, bool& Out) const
	{
		const auto Found = Bools.find(Name);
		if (Found == Bools.end()) { return false; }
		Out = Found->second;
		return true;
	}
};
struct FJsonReader { const FString* Text; };
template <class C = TCHAR> struct TJsonReaderFactory { static FJsonReader Create(const FString& Json) { return FJsonReader{ &Json }; } };
struct FJsonSerializer { static bool Deserialize(const FJsonReader& Reader, TSharedPtr<FJsonObject>& Out); };

// ---- the speed log's jobs: how long each took in all, by name
extern std::map<std::string, double> GJobSeconds;
struct FProofJob
{
	const char* Name;
	double Began;
	explicit FProofJob(const char* In) : Name(In), Began(FPlatformTime::Seconds()) {}
	~FProofJob() { GJobSeconds[Name] += FPlatformTime::Seconds() - Began; }
};
#define THEATER_SPEED_SCOPE(Name) FProofJob ProofJob##Name(#Name)
