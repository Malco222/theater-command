#pragma once
#include "CoreMinimal.h"
struct IConsoleVariable
{
	double V = 0;
	int32 GetInt() const { return (int32)V; }
	float GetFloat() const { return (float)V; }
};
template <class T> struct TAutoConsoleVariable
{
	T V;
	TAutoConsoleVariable(const TCHAR* N, T D, const TCHAR*, int = 0) : V(D)
	{
		const std::string M = std::string(N) + "=";
		const size_t P = GCommandLine.find(M);
		if (P != std::string::npos) V = (T)atof(GCommandLine.c_str() + P + M.size());
	}
	T GetValueOnAnyThread() const { return V; }
	T GetValueOnGameThread() const { return V; }
};
struct FAutoConsoleCommand
{
	template <class... X> FAutoConsoleCommand(X&&...) {}
};
