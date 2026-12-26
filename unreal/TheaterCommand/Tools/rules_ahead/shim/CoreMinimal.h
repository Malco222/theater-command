#pragma once
// Stand-ins for the things of Unreal's that Rules/RulesHost.cpp, LaunchAhead.cpp and the start of the campaign's session
// use, written by hand for Tools/rules_ahead/run.sh. Nothing of Epic's is copied here. They behave as the engine's do in
// what those files ask of them. Two things to know: a letter is one byte here (the proof's texts are plain ASCII), and
// FString's == takes no notice of capitals, as the engine's does not.
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

typedef char TCHAR;
typedef char ANSICHAR;
typedef char16_t UTF16CHAR;
typedef int int32;
typedef long long int64;
typedef unsigned char uint8;
typedef unsigned short uint16;
typedef unsigned int uint32;
typedef unsigned long long uint64;
#define TEXT(x) x
#define THIRD_PARTY_INCLUDES_START
#define THIRD_PARTY_INCLUDES_END
#define DECLARE_LOG_CATEGORY_EXTERN(Category, Default, Compiled)
/** Every line the game writes to its log: on the proof's own error output, and counted (shim.cpp). */
void ShimLog(const char* Format, ...) __attribute__((format(printf, 1, 2)));
#define UE_LOG(Category, Level, Format, ...) ShimLog(Format, ##__VA_ARGS__)
#define MoveTemp(x) std::move(x)

namespace ESearchCase { enum Type { CaseSensitive, IgnoreCase }; }
enum class EAllowShrinking { No, Yes };
enum { INDEX_NONE = -1 };

template <class T> struct TArray
{
	std::vector<T> D;
	void Reset() { D.clear(); }
	void Empty() { D.clear(); }
	void Add(const T& V) { D.push_back(V); }
	int32 Num() const { return static_cast<int32>(D.size()); }
	bool IsEmpty() const { return D.empty(); }
	T& operator[](int32 At) { return D.at(static_cast<size_t>(At)); }
	const T& operator[](int32 At) const { return D.at(static_cast<size_t>(At)); }
	T* GetData() { return D.data(); }
	const T* GetData() const { return D.data(); }
	void Append(const T* From, int32 Count) { D.insert(D.end(), From, From + Count); }
	void RemoveAt(int32 At, int32 Count, EAllowShrinking = EAllowShrinking::Yes) { D.erase(D.begin() + At, D.begin() + At + Count); }
	bool Find(const T& V, int32& OutAt) const
	{
		const auto Found = std::find(D.begin(), D.end(), V);
		OutAt = Found == D.end() ? INDEX_NONE : static_cast<int32>(Found - D.begin());
		return Found != D.end();
	}
	auto begin() const { return D.begin(); }
	auto end() const { return D.end(); }
};

struct FString
{
	std::string S;
	FString() {}
	FString(const char* C) : S(C ? C : "") {}
	FString(const std::string& C) : S(C) {}
	/** (the rules inside the game hand back sixteen-bit letters: never reached here, where there is no engine inside) */
	FString(int32 Count, const UTF16CHAR* Chars) { for (int32 I = 0; I < Count; ++I) { S.push_back(static_cast<char>(Chars[I])); } }
	const char* operator*() const { return S.c_str(); }
	int32 Len() const { return static_cast<int32>(S.size()); }
	bool IsEmpty() const { return S.empty(); }
	void Reserve(int32) {}
	void Reset(int32 = 0) { S.clear(); }
	void Empty() { S.clear(); }
	void AppendChar(TCHAR C) { S.push_back(C); }
	FString& operator+=(const FString& Other) { S += Other.S; return *this; }
	FString& operator+=(const char* Other) { S += Other; return *this; }
	FString& operator+=(char Other) { S.push_back(Other); return *this; }
	FString Mid(int32 From) const { return FString(From >= Len() ? std::string() : S.substr(static_cast<size_t>(From))); }
	static std::string Low(std::string V) { for (char& C : V) { C = static_cast<char>(std::tolower(static_cast<unsigned char>(C))); } return V; }
	bool StartsWith(const char* Head) const { return Low(S).rfind(Low(Head), 0) == 0; }
	bool Contains(const char* Part) const { return Low(S).find(Low(Part)) != std::string::npos; }
	bool Equals(const FString& Other, ESearchCase::Type How = ESearchCase::CaseSensitive) const { return How == ESearchCase::IgnoreCase ? Low(S) == Low(Other.S) : S == Other.S; }
	static FString ConstructFromPtrSize(const ANSICHAR* From, int32 Count) { return FString(std::string(From, static_cast<size_t>(Count))); }
	static FString Printf(const char* Format, ...) __attribute__((format(printf, 1, 2)))
	{
		va_list Args, Again;
		va_start(Args, Format);
		va_copy(Again, Args);
		const int Wide = std::vsnprintf(nullptr, 0, Format, Args);
		va_end(Args);
		std::string Out(static_cast<size_t>(Wide > 0 ? Wide : 0), '\0');
		std::vsnprintf(Out.data(), Out.size() + 1, Format, Again);
		va_end(Again);
		return FString(Out);
	}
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
		while (A < B && std::isspace(static_cast<unsigned char>(S[A]))) { ++A; }
		while (B > A && std::isspace(static_cast<unsigned char>(S[B - 1]))) { --B; }
		S = S.substr(A, B - A);
	}
	auto begin() const { return S.begin(); }
	auto end() const { return S.end(); }
};
/** As the engine's: capitals count for nothing. (What must tell TC_far from TC_FAR asks Equals for it.) */
inline bool operator==(const FString& A, const FString& B) { return FString::Low(A.S) == FString::Low(B.S); }
inline bool operator!=(const FString& A, const FString& B) { return !(A == B); }
inline bool operator==(const FString& A, const char* B) { return FString::Low(A.S) == FString::Low(B); }
inline bool operator!=(const FString& A, const char* B) { return !(A == B); }
inline FString operator+(const FString& A, const FString& B) { return FString(A.S + B.S); }
inline FString operator+(const FString& A, const char* B) { return FString(A.S + B); }
inline FString operator+(const char* A, const FString& B) { return FString(std::string(A) + B.S); }

struct FCString { static int32 Atoi(const TCHAR* C) { return std::atoi(C); } static int32 Strcmp(const TCHAR* A, const TCHAR* B) { return std::strcmp(A, B); } };
struct FMath
{
	template <class T> static T Clamp(T X, T Low, T High) { return X < Low ? Low : (High < X ? High : X); }
	template <class T> static T Max(T A, T B) { return A < B ? B : A; }
	template <class T> static T Min(T A, T B) { return B < A ? B : A; }
	static bool IsFinite(double X) { return std::isfinite(X); }
};

/** Text as bytes for a pipe: here it is bytes already. */
struct FTCHARToUTF8
{
	std::string Kept;
	FTCHARToUTF8(const TCHAR* From, int32 Count) : Kept(From, static_cast<size_t>(Count)) {}
	explicit FTCHARToUTF8(const TCHAR* From) : Kept(From) {}
	const char* Get() const { return Kept.c_str(); }
	int32 Length() const { return static_cast<int32>(Kept.size()); }
};
struct FTCHARToUTF16
{
	std::u16string Kept;
	FTCHARToUTF16(const TCHAR* From, int32 Count) { for (int32 I = 0; I < Count; ++I) { Kept.push_back(static_cast<char16_t>(static_cast<unsigned char>(From[I]))); } }
	const char16_t* Get() const { return Kept.c_str(); }
	int32 Length() const { return static_cast<int32>(Kept.size()); }
};

template <class T> struct TUniquePtr
{
	std::unique_ptr<T> P;
	TUniquePtr() {}
	TUniquePtr(std::nullptr_t) {}
	explicit TUniquePtr(T* Raw) : P(Raw) {}
	TUniquePtr(TUniquePtr&& Other) noexcept : P(std::move(Other.P)) {}
	TUniquePtr& operator=(TUniquePtr&& Other) noexcept { P = std::move(Other.P); return *this; }
	bool IsValid() const { return P != nullptr; }
	T* operator->() const { return P.get(); }
	T& operator*() const { return *P; }
	T* Get() const { return P.get(); }
	T* Release() { return P.release(); }
	void Reset() { P.reset(); }
};
template <class T, class... A> TUniquePtr<T> MakeUnique(A&&... Args) { return TUniquePtr<T>(new T(std::forward<A>(Args)...)); }

struct FCriticalSection { std::recursive_mutex M; };
struct FScopeLock
{
	std::recursive_mutex& M;
	explicit FScopeLock(FCriticalSection* Section) : M(Section->M) { M.lock(); }
	~FScopeLock() { M.unlock(); }
};

struct FPlatformTime { static double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); } };

// ---- the launch's words, and whether this is the game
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
		while (B < All.size() && !std::isspace(static_cast<unsigned char>(All[B])) && !(bStopOnSeparator && (All[B] == ',' || All[B] == ')'))) { ++B; }
		Out.S = All.substr(From, B - From);
		return true;
	}
	/** "-Word" standing by itself among the launch's words, whatever its capitals. */
	static bool Param(const TCHAR* Stream, const TCHAR* Word)
	{
		const std::string All = FString::Low(Stream), Key = FString::Low(Word);
		for (size_t A = All.find(Key); A != std::string::npos; A = All.find(Key, A + 1))
		{
			const size_t B = A + Key.size();
			if (A > 0 && (All[A - 1] == '-' || All[A - 1] == '/') && (A < 2 || std::isspace(static_cast<unsigned char>(All[A - 2]))) && (B == All.size() || std::isspace(static_cast<unsigned char>(All[B]))))
			{
				return true;
			}
		}
		return false;
	}
};

// ---- the console's variables
enum EConsoleVariableFlags { ECVF_Default, ECVF_SetByCode, ECVF_SetByConsole };
struct IConsoleVariable { double Held = 0; int32 GetInt() const { return static_cast<int32>(Held); } void Set(const TCHAR* Text, EConsoleVariableFlags) { Held = std::atof(Text); } };
struct IConsoleManager
{
	std::map<std::string, IConsoleVariable*> All;
	static IConsoleManager& Get() { static IConsoleManager Manager; return Manager; }
	IConsoleVariable* FindConsoleVariable(const TCHAR* Name) const { const auto Found = All.find(FString::Low(Name)); return Found == All.end() ? nullptr : Found->second; }
};
template <class T> struct TAutoConsoleVariable
{
	IConsoleVariable Variable;
	TAutoConsoleVariable(const TCHAR* Name, T AsItComes, const TCHAR*, EConsoleVariableFlags = ECVF_Default) { Variable.Held = static_cast<double>(AsItComes); IConsoleManager::Get().All[FString::Low(Name)] = &Variable; }
	T GetValueOnGameThread() const { return static_cast<T>(Variable.Held); }
};

// ---- files and folders
extern std::string GProjectDir; // (the game's own folder, TheaterCommand: Content, Saved and Intermediate lie in it)
struct FPaths
{
	static FString ProjectContentDir() { return FString(GProjectDir + "/Content/"); }
	static FString ProjectIntermediateDir() { return FString(GProjectDir + "/Intermediate/"); }
	static FString ProjectSavedDir() { return FString(GProjectDir + "/Saved/"); }
	static FString Join(const FString& A, const FString& B) { return FString(A.S.empty() || A.S.back() == '/' ? A.S + B.S : A.S + "/" + B.S); }
	template <class... Rest> static FString Combine(const FString& A, const FString& B, const Rest&... More) { return sizeof...(More) == 0 ? Join(A, B) : CombineMore(Join(A, B), More...); }
	template <class... Rest> static FString CombineMore(const FString& A, const FString& B, const Rest&... More) { return Combine(A, B, More...); }
	static FString CombineMore(const FString& A) { return A; }
	static FString ConvertRelativePathToFull(const FString& Path);
	static FString GetCleanFilename(const FString& Path) { const size_t At = Path.S.rfind('/'); return FString(At == std::string::npos ? Path.S : Path.S.substr(At + 1)); }
	static bool FileExists(const FString& Path);
};
struct IFileManager
{
	static IFileManager& Get() { static IFileManager Manager; return Manager; }
	bool FileExists(const TCHAR* Path) const;
};
struct FFileHelper
{
	enum class EEncodingOptions { AutoDetect, ForceUTF8WithoutBOM };
	static bool LoadFileToString(FString& Out, const TCHAR* Path);
	static bool SaveStringToFile(const FString& Text, const TCHAR* Path, EEncodingOptions = EEncodingOptions::AutoDetect);
};
