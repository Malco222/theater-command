#pragma once
#include "Async/Future.h"
enum class EAsyncExecution { ThreadPool };
enum EThreadPriority { TPri_Normal, TPri_Lowest };
template <class F> TFuture<void> AsyncThread(F Work, uint32 = 0, EThreadPriority = TPri_Normal)
{
	TPromise<void> Promise;
	TFuture<void> Done = Promise.GetFuture();
	std::thread([Work = std::move(Work), Promise]() mutable { { auto Mine = std::move(Work); Mine(); } Promise.SetValue(); }).detach();
	return Done;
}
template <class F> TFuture<void> Async(EAsyncExecution, F Work) { return AsyncThread(std::move(Work)); }
