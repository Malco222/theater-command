#pragma once
#include "CoreMinimal.h"
/** What an object is known by after it is gone; here its address. */
struct FObjectKey { const void* Of = nullptr; FObjectKey() {} explicit FObjectKey(const void* P) : Of(P) {} const void* ResolveObjectPtr() const { return Of; } bool operator<(const FObjectKey& O) const { return Of < O.Of; } bool operator==(const FObjectKey& O) const { return Of == O.Of; } };
