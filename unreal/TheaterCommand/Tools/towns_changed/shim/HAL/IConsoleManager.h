#pragma once
#include "CoreMinimal.h"
template <class T> struct TAutoConsoleVariable { T V; TAutoConsoleVariable(const TCHAR*, T D, const TCHAR*, int = 0) : V(D) {} T GetValueOnAnyThread() const { return V; } T GetValueOnGameThread() const { return V; } };
