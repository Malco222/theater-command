#pragma once
// Stand-ins for the few things of Unreal's that LaunchAhead.cpp uses, written by hand for Tools/launch_ahead/run.sh.
// Nothing of Epic's is copied here. They behave as the engine's do in what the file asks of them: a launch word is
// found whatever its capitals and read up to the next blank, a variable's name is found whatever its capitals.
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

typedef char TCHAR;
typedef int int32;
#define TEXT(x) x
#define DECLARE_LOG_CATEGORY_EXTERN(Category, Default, Compiled)
#define UE_LOG(Category, Level, Format, ...) do { std::fprintf(stderr, Format "\n", ##__VA_ARGS__); } while (0)

namespace ESearchCase { enum Type { CaseSensitive, IgnoreCase }; }

template <class T> struct TArray
{
	std::vector<T> D;
	void Reset() { D.clear(); }
	void Add(const T& V) { D.push_back(V); }
	int32 Num() const { return (int32)D.size(); }
	auto begin() const { return D.begin(); }
	auto end() const { return D.end(); }
};

struct FString
{
	std::string S;
	FString() {}
	FString(const char* C) : S(C ? C : "") {}
	FString(const std::string& C) : S(C) {}
	const char* operator*() const { return S.c_str(); }
	static std::string Low(std::string V) { for (char& C : V) { C = (char)std::tolower((unsigned char)C); } return V; }
	int32 ParseIntoArray(TArray<FString>& Out, const TCHAR* Mark, bool bCullEmpty = true) const
	{
		Out.Reset();
		const size_t Wide = std::strlen(Mark);
		for (size_t A = 0;;)
		{
			const size_t B = S.find(Mark, A);
			const std::string Part = S.substr(A, B == std::string::npos ? B : B - A);
			if (!bCullEmpty || !Part.empty()) { Out.Add(FString(Part)); }
			if (B == std::string::npos) { break; }
			A = B + Wide;
		}
		return Out.Num();
	}
	bool Split(const FString& Mark, FString* Left, FString* Right) const
	{
		const size_t A = Low(S).find(Low(Mark.S));
		if (A == std::string::npos) { return false; }
		const std::string L = S.substr(0, A), R = S.substr(A + Mark.S.size());
		if (Left) { Left->S = L; }
		if (Right) { Right->S = R; }
		return true;
	}
	void TrimStartAndEndInline()
	{
		size_t A = 0, B = S.size();
		while (A < B && std::isspace((unsigned char)S[A])) { ++A; }
		while (B > A && std::isspace((unsigned char)S[B - 1])) { --B; }
		S = S.substr(A, B - A);
	}
	bool Equals(const FString& Other, ESearchCase::Type How = ESearchCase::CaseSensitive) const { return How == ESearchCase::IgnoreCase ? Low(S) == Low(Other.S) : S == Other.S; }
};

struct FCString { static int32 Atoi(const TCHAR* C) { return std::atoi(C); } };

extern std::string GCommandLine;
extern bool GRunningGame, GRunningCommandlet;
struct FCommandLine { static const TCHAR* Get() { return GCommandLine.c_str(); } };
inline bool IsRunningGame() { return GRunningGame; }
inline bool IsRunningCommandlet() { return GRunningCommandlet; }

struct FParse
{
	static bool Value(const TCHAR* Stream, const TCHAR* Match, FString& Out, bool bStopOnSeparator = true)
	{
		const std::string All(Stream), Low = FString::Low(All), Key = FString::Low(Match);
		const size_t A = Low.find(Key);
		if (A == std::string::npos) { return false; }
		size_t B = A + Key.size();
		const size_t From = B;
		while (B < All.size() && !std::isspace((unsigned char)All[B]) && !(bStopOnSeparator && (All[B] == ',' || All[B] == ')'))) { ++B; }
		Out.S = All.substr(From, B - From);
		return true;
	}
};

struct FPlatformTime { static double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); } };

enum EConsoleVariableFlags { ECVF_Default, ECVF_SetByCode, ECVF_SetByConsole };
struct IConsoleVariable { double Held = 0; int32 GetInt() const { return (int32)Held; } void Set(const TCHAR* Text, EConsoleVariableFlags) { Held = std::atof(Text); } };
struct IConsoleManager
{
	std::map<std::string, IConsoleVariable*> All;
	static IConsoleManager& Get() { static IConsoleManager Manager; return Manager; }
	IConsoleVariable* FindConsoleVariable(const TCHAR* Name) const { const auto Found = All.find(FString::Low(Name)); return Found == All.end() ? nullptr : Found->second; }
};
template <class T> struct TAutoConsoleVariable
{
	IConsoleVariable Variable;
	TAutoConsoleVariable(const TCHAR* Name, T AsItComes, const TCHAR*, EConsoleVariableFlags = ECVF_Default) { Variable.Held = (double)AsItComes; IConsoleManager::Get().All[FString::Low(Name)] = &Variable; }
	T GetValueOnGameThread() const { return (T)Variable.Held; }
};
