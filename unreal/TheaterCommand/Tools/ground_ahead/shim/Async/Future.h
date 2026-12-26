#pragma once
#include "CoreMinimal.h"
#include <condition_variable>
#include <mutex>
// (as the engine's: one state between the promise and its future; anyone may wait on the future, as often as he likes)
struct FSaid { std::mutex M; std::condition_variable C; bool b = false; void Say() { std::lock_guard<std::mutex> L(M); b = true; C.notify_all(); } void Wait() { std::unique_lock<std::mutex> L(M); C.wait(L, [this] { return b; }); } };
template <class T> struct TFuture; template <class T> struct TPromise;
template <> struct TFuture<void> { std::shared_ptr<FSaid> S; TFuture() {} explicit TFuture(std::shared_ptr<FSaid> X) : S(std::move(X)) {} TFuture(TFuture&&) = default; TFuture& operator=(TFuture&&) = default; TFuture(const TFuture&) = delete; bool IsValid() const { return S != nullptr; } void Wait() const { S->Wait(); } };
template <> struct TPromise<void> { std::shared_ptr<FSaid> S = std::make_shared<FSaid>(); TFuture<void> GetFuture() { return TFuture<void>(S); } void SetValue() { S->Say(); } };
