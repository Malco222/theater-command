#pragma once
#include "CoreMinimal.h"
enum EConsoleVariableFlags { ECVF_Default, ECVF_SetByCode, ECVF_SetByConsole };
struct IConsoleVariable { double V; int32 GetInt() const { return (int32)V; } void Set(const char* T, EConsoleVariableFlags) { V = atof(T); } };
struct IConsoleManager
{
	std::map<std::string, IConsoleVariable*> All;
	static IConsoleManager& Get() { static IConsoleManager M; return M; }
	static std::string Low(std::string S) { for (char& C : S) C = (char)tolower(C); return S; }
	IConsoleVariable* FindConsoleVariable(const char* Name) const { auto I = All.find(Low(Name)); return I == All.end() ? nullptr : I->second; }
};
template <class T> struct TAutoConsoleVariable
{
	IConsoleVariable Held;
	TAutoConsoleVariable(const char* Name, T D, const char*, EConsoleVariableFlags = ECVF_Default) : Held{ (double)D } { IConsoleManager::Get().All[IConsoleManager::Low(Name)] = &Held; }
	T GetValueOnAnyThread() const { return (T)Held.V; } T GetValueOnGameThread() const { return (T)Held.V; }
};
