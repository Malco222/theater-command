#pragma once

#include <functional>
#include <map>
#include <string>
#include <type_traits>
#include "CoreMinimal.h"
struct IConsoleVariable
{
	double V = 0;
	int32 GetInt() const { return (int32)V; }
	float GetFloat() const { return (float)V; }
};
/** Every console variable by its name, for a test to set. (They are made before main() reads the command line.) */
inline std::map<std::string, std::function<void(double)>>& ConsoleByName()
{
	static std::map<std::string, std::function<void(double)>> All;
	return All;
}
template <class T> struct TAutoConsoleVariable
{
	T V;
	TAutoConsoleVariable(const TCHAR* N, T D, const TCHAR*, int = 0) : V(D)
	{
		const std::string M = std::string(N) + "=";
		const size_t P = GCommandLine.find(M);
		if (P != std::string::npos) V = (T)atof(GCommandLine.c_str() + P + M.size());
		if constexpr (std::is_arithmetic_v<T>) { ConsoleByName()[N] = [this](double A) { V = static_cast<T>(A); }; }
	}
	T GetValueOnAnyThread() const { return V; }
	T GetValueOnGameThread() const { return V; }
};
struct FAutoConsoleCommand
{
	template <class... X> FAutoConsoleCommand(X&&...) {}
};
