#pragma once

// A small stand-in for the few pieces of Unreal's core that the battle's screens are written with, so that their real
// drawing code (Battle/LandBattleScreen.cpp, Battle/AirBattleScreen.cpp) can be compiled and run in the cloud, where
// there is no Unreal: what they would hand to the engine is written down instead (Tools/land_screen/run.sh). It copies
// no engine code; only the names and the meaning of what the screens call. Not for the game: nothing under Source/
// may include it.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using int32 = std::int32_t;
using uint32 = std::uint32_t;
using int64 = std::int64_t;
using uint64 = std::uint64_t;
using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using TCHAR = wchar_t;

#define TEXT_IN(X) L##X
#define TEXT(X) TEXT_IN(X)
#define UE_ARRAY_COUNT(A) (static_cast<int32>(sizeof(A) / sizeof((A)[0])))
#define INDEX_NONE (-1)
#define UE_DOUBLE_PI (3.141592653589793238462643383279502884)
#define UE_PI (3.1415926535897932f)
#define UE_LOG(Category, Verbosity, Format, ...) ShimLog(Format, ##__VA_ARGS__)
#define DECLARE_LOG_CATEGORY_EXTERN(Name, A, B)
#define check(X) do { } while (false)

namespace ESearchCase { enum Type { CaseSensitive, IgnoreCase }; }
namespace ESearchDir { enum Type { FromStart, FromEnd }; }

inline std::wstring ShimWide(const char* Utf8)
{
	std::wstring Out;
	const unsigned char* P = reinterpret_cast<const unsigned char*>(Utf8 ? Utf8 : "");
	while (*P)
	{
		std::uint32_t C = *P++;
		int More = C >= 0xF0 ? 3 : C >= 0xE0 ? 2 : C >= 0xC0 ? 1 : 0;
		C = More == 3 ? C & 0x07u : More == 2 ? C & 0x0Fu : More == 1 ? C & 0x1Fu : C;
		while (More-- > 0 && *P)
		{
			C = (C << 6) | (*P++ & 0x3Fu);
		}
		Out.push_back(static_cast<wchar_t>(C));
	}
	return Out;
}

inline std::string ShimNarrow(const std::wstring& Wide)
{
	std::string Out;
	for (const wchar_t W : Wide)
	{
		const std::uint32_t C = static_cast<std::uint32_t>(W);
		if (C < 0x80u) { Out.push_back(static_cast<char>(C)); }
		else if (C < 0x800u) { Out.push_back(static_cast<char>(0xC0u | (C >> 6))); Out.push_back(static_cast<char>(0x80u | (C & 0x3Fu))); }
		else { Out.push_back(static_cast<char>(0xE0u | (C >> 12))); Out.push_back(static_cast<char>(0x80u | ((C >> 6) & 0x3Fu))); Out.push_back(static_cast<char>(0x80u | (C & 0x3Fu))); }
	}
	return Out;
}

template <class T>
class TArray
{
public:
	std::vector<T> V;
	TArray() = default;
	TArray(std::initializer_list<T> Of) : V(Of) {}
	int32 Num() const { return static_cast<int32>(V.size()); }
	bool IsEmpty() const { return V.empty(); }
	bool IsValidIndex(int32 At) const { return At >= 0 && At < Num(); }
	int32 Add(const T& One) { V.push_back(One); return Num() - 1; }
	int32 Emplace(const T& One) { return Add(One); }
	template <class... A> T& Emplace_GetRef(A&&... Args) { V.emplace_back(std::forward<A>(Args)...); return V.back(); }
	int32 AddDefaulted() { V.emplace_back(); return static_cast<int32>(V.size()) - 1; }
	template <class K> int32 IndexOfByKey(const K& Key) const { for (size_t I = 0; I < V.size(); ++I) { if (V[I] == Key) return static_cast<int32>(I); } return -1; }
	T& AddDefaulted_GetRef() { V.emplace_back(); return V.back(); }
	void Append(const TArray& Other) { V.insert(V.end(), Other.V.begin(), Other.V.end()); }
	void Insert(const T& One, int32 At) { V.insert(V.begin() + At, One); }
	void Reset(int32 = 0) { V.clear(); }
	void Empty(int32 = 0) { V.clear(); }
	void Reserve(int32 N) { V.reserve(static_cast<size_t>(N)); }
	void SetNum(int32 N) { V.resize(static_cast<size_t>(N)); }
	void RemoveAt(int32 At, int32 Count = 1) { V.erase(V.begin() + At, V.begin() + At + Count); }
	T& Last(int32 Back = 0) { return V[V.size() - 1 - static_cast<size_t>(Back)]; }
	const T& Last(int32 Back = 0) const { return V[V.size() - 1 - static_cast<size_t>(Back)]; }
	T Pop() { T Out = V.back(); V.pop_back(); return Out; }
	bool Contains(const T& One) const { return std::find(V.begin(), V.end(), One) != V.end(); }
	template <class F> bool ContainsByPredicate(F Is) const { return std::any_of(V.begin(), V.end(), Is); }
	template <class F> auto FindByPredicate(F Is) { const auto At = std::find_if(V.begin(), V.end(), Is); return At == V.end() ? nullptr : &*At; }
	template <class F> int32 IndexOfByPredicate(F Is) const { const auto At = std::find_if(V.begin(), V.end(), Is); return At == V.end() ? -1 : static_cast<int32>(At - V.begin()); }
	void Swap(int32 One, int32 Other) { std::swap(V[static_cast<size_t>(One)], V[static_cast<size_t>(Other)]); }
	template <class F> void Sort(F Less) { std::sort(V.begin(), V.end(), Less); }
	template <class F> void StableSort(F Less) { std::stable_sort(V.begin(), V.end(), Less); }
	const T* GetData() const { return V.data(); }
	T& operator[](int32 At) { return V[static_cast<size_t>(At)]; }
	const T& operator[](int32 At) const { return V[static_cast<size_t>(At)]; }
	auto begin() { return V.begin(); }
	auto end() { return V.end(); }
	auto begin() const { return V.begin(); }
	auto end() const { return V.end(); }
};

class FString
{
public:
	std::wstring S;
	FString() = default;
	FString(const TCHAR* Of) : S(Of ? Of : L"") {}
	FString(const std::wstring& Of) : S(Of) {}
	int32 Len() const { return static_cast<int32>(S.size()); }
	bool IsEmpty() const { return S.empty(); }
	void Reset() { S.clear(); }
	void Empty() { S.clear(); }
	const TCHAR* operator*() const { return S.c_str(); }
	TCHAR operator[](int32 At) const { return S[static_cast<size_t>(At)]; }
	TCHAR& operator[](int32 At) { return S[static_cast<size_t>(At)]; }
	FString Left(int32 N) const { return FString(S.substr(0, static_cast<size_t>(std::clamp(N, 0, Len())))); }
	FString LeftChop(int32 N) const { return Left(Len() - N); }
	FString Right(int32 N) const { return FString(S.substr(static_cast<size_t>(std::clamp(Len() - N, 0, Len())))); }
	FString RightChop(int32 N) const { return FString(S.substr(static_cast<size_t>(std::clamp(N, 0, Len())))); }
	FString Mid(int32 At, int32 N = 1 << 30) const { return At >= Len() ? FString() : FString(S.substr(static_cast<size_t>(At), static_cast<size_t>(N))); }
	void LeftChopInline(int32 N) { S = LeftChop(N).S; }
	FString TrimEnd() const { std::wstring T = S; while (!T.empty() && std::iswspace(static_cast<wint_t>(T.back()))) T.pop_back(); return FString(T); }
	FString TrimStart() const { size_t K = 0; while (K < S.size() && std::iswspace(static_cast<wint_t>(S[K]))) ++K; return FString(S.substr(K)); }
	FString TrimStartAndEnd() const { return TrimStart().TrimEnd(); }
	FString ToUpper() const { std::wstring T = S; for (wchar_t& C : T) C = static_cast<wchar_t>(std::towupper(static_cast<wint_t>(C))); return FString(T); }
	FString ToLower() const { std::wstring T = S; for (wchar_t& C : T) C = static_cast<wchar_t>(std::towlower(static_cast<wint_t>(C))); return FString(T); }
	bool StartsWith(const FString& W, ESearchCase::Type = ESearchCase::IgnoreCase) const { return S.rfind(W.S, 0) == 0; }
	bool EndsWith(const FString& W, ESearchCase::Type = ESearchCase::IgnoreCase) const { return S.size() >= W.S.size() && S.compare(S.size() - W.S.size(), W.S.size(), W.S) == 0; }
	bool Contains(const FString& W, ESearchCase::Type = ESearchCase::IgnoreCase) const { return S.find(W.S) != std::wstring::npos; }
	int32 Find(const FString& W, ESearchCase::Type = ESearchCase::IgnoreCase) const { const size_t K = S.find(W.S); return K == std::wstring::npos ? INDEX_NONE : static_cast<int32>(K); }
	bool FindChar(TCHAR C, int32& Out) const { const size_t K = S.find(C); Out = K == std::wstring::npos ? INDEX_NONE : static_cast<int32>(K); return Out >= 0; }
	bool Equals(const FString& W, ESearchCase::Type Case = ESearchCase::CaseSensitive) const { return Case == ESearchCase::CaseSensitive ? S == W.S : ToLower().S == W.ToLower().S; }
	FString Replace(const TCHAR* From, const TCHAR* To, ESearchCase::Type = ESearchCase::IgnoreCase) const { FString Out = *this; Out.ReplaceInline(From, To); return Out; }
	int32 ReplaceInline(const TCHAR* From, const TCHAR* To, ESearchCase::Type = ESearchCase::IgnoreCase)
	{
		const std::wstring A(From), B(To);
		int32 N = 0;
		for (size_t K = S.find(A); !A.empty() && K != std::wstring::npos; K = S.find(A, K + B.size())) { S.replace(K, A.size(), B); ++N; }
		return N;
	}
	bool Split(const FString& On, FString* OutLeft, FString* OutRight) const
	{
		const size_t K = S.find(On.S);
		if (K == std::wstring::npos) return false;
		const std::wstring L = S.substr(0, K), R = S.substr(K + On.S.size());
		if (OutLeft) OutLeft->S = L;
		if (OutRight) OutRight->S = R;
		return true;
	}
	int32 ParseIntoArray(TArray<FString>& Out, const TCHAR* On, bool bCull = true) const
	{
		Out.Reset();
		const std::wstring D(On);
		size_t At = 0;
		for (;;)
		{
			const size_t K = S.find(D, At);
			const std::wstring Piece = S.substr(At, K == std::wstring::npos ? std::wstring::npos : K - At);
			if (!bCull || !Piece.empty()) Out.Add(FString(Piece));
			if (K == std::wstring::npos) break;
			At = K + D.size();
		}
		return Out.Num();
	}
	void AppendChar(TCHAR C) { S.push_back(C); }
	FString& operator+=(const FString& W) { S += W.S; return *this; }
	FString& operator+=(TCHAR C) { S.push_back(C); return *this; }
	friend FString operator+(const FString& A, const FString& B) { return FString(A.S + B.S); }
	friend FString operator+(const FString& A, const TCHAR* B) { return FString(A.S + B); }
	friend FString operator+(const TCHAR* A, const FString& B) { return FString(std::wstring(A) + B.S); }
	friend FString operator/(const FString& A, const TCHAR* B) { return FString(A.S + L"/" + B); }
	friend FString operator/(const FString& A, const FString& B) { return FString(A.S + L"/" + B.S); }
	friend bool operator==(const FString& A, const FString& B) { return A.S == B.S; }
	friend bool operator==(const FString& A, const TCHAR* B) { return A.S == B; }
	friend bool operator<(const FString& A, const FString& B) { return A.S < B.S; }
	template <class... A>
	static FString Printf(const TCHAR* Format, A... Args)
	{
		// (Unreal's %s is a TCHAR string; the C library's wide printf wants %ls for it)
		std::wstring F(Format);
		for (size_t K = 0; K + 1 < F.size(); ++K)
		{
			if (F[K] != L'%') continue;
			if (F[K + 1] == L'%') { ++K; continue; }
			size_t E = K + 1;
			while (E < F.size() && !std::iswalpha(static_cast<wint_t>(F[E]))) ++E;
			if (E < F.size() && F[E] == L's') { F.insert(E, L"l"); }
			K = E;
		}
		wchar_t Out[2048];
		const int N = std::swprintf(Out, 2048, F.c_str(), Args...);
		return FString(std::wstring(Out, static_cast<size_t>(std::max(0, N))));
	}
	static FString FromInt(int32 N) { return FString(std::to_wstring(N)); }
	static FString ChrN(int32 N, TCHAR C) { return FString(std::wstring(static_cast<size_t>(std::max(0, N)), C)); }
	static FString SanitizeFloat(double V, int32 Least = 1)
	{
		std::wstring T = std::to_wstring(V);
		while (!T.empty() && T.back() == L'0') T.pop_back();
		if (!T.empty() && T.back() == L'.') { if (Least > 0) T += L"0"; else T.pop_back(); }
		return FString(T);
	}
	static FString FormatAsNumber(int32 N)
	{
		std::wstring T = std::to_wstring(std::abs(N));
		for (int32 K = static_cast<int32>(T.size()) - 3; K > 0; K -= 3) T.insert(static_cast<size_t>(K), L",");
		return FString((N < 0 ? L"-" : L"") + T);
	}
};

template <class... A> void ShimLog(const TCHAR* Format, A... Args)
{
	std::fprintf(stderr, "log: %s\n", ShimNarrow(FString::Printf(Format, Args...).S).c_str());
}

inline std::wstring UTF8_TO_TCHAR(const char* Of) { return ShimWide(Of); }
struct ShimUtf8 { std::string S; operator const char*() const { return S.c_str(); } const char* Get() const { return S.c_str(); } };
inline ShimUtf8 TCHAR_TO_UTF8(const TCHAR* Of) { return { ShimNarrow(Of) }; }

struct FChar
{
	static bool IsWhitespace(TCHAR C) { return std::iswspace(static_cast<wint_t>(C)) != 0; }
	static bool IsUpper(TCHAR C) { return std::iswupper(static_cast<wint_t>(C)) != 0; }
	static bool IsDigit(TCHAR C) { return C >= L'0' && C <= L'9'; }
	static TCHAR ToUpper(TCHAR C) { return static_cast<TCHAR>(std::towupper(static_cast<wint_t>(C))); }
	static TCHAR ToLower(TCHAR C) { return static_cast<TCHAR>(std::towlower(static_cast<wint_t>(C))); }
};
struct FCString
{
	static int32 Atoi(const TCHAR* W) { return static_cast<int32>(std::wcstol(W, nullptr, 10)); }
	static double Atod(const TCHAR* W) { return std::wcstod(W, nullptr); }
	static int32 Strcmp(const TCHAR* A, const TCHAR* B) { return std::wcscmp(A, B); }
	static int32 Stricmp(const TCHAR* A, const TCHAR* B) { return FString(A).ToLower().S.compare(FString(B).ToLower().S); }
};

struct FName
{
	std::wstring S;
	FName() = default;
	FName(const TCHAR* Of) : S(Of) {}
	bool operator==(const FName& O) const { return S == O.S; }
	bool operator<(const FName& O) const { return S < O.S; }
};

template <class K, class V>
class TMap
{
public:
	std::map<K, V> M;
	const V* Find(const K& Key) const { const auto It = M.find(Key); return It == M.end() ? nullptr : &It->second; }
	V* Find(const K& Key) { const auto It = M.find(Key); return It == M.end() ? nullptr : &It->second; }
	V& Add(const K& Key, const V& Value) { return M[Key] = Value; }
	V& FindOrAdd(const K& Key) { return M[Key]; }
	bool Contains(const K& Key) const { return M.count(Key) > 0; }
	int32 Num() const { return static_cast<int32>(M.size()); }
	void Reset() { M.clear(); }
	void Empty() { M.clear(); }
};

/** A set, as the headers the screens draw in name it (Battle/LandSoldiers.h since the join of 25 December 2026). */
template <class T>
class TSet
{
public:
	std::set<T> S;
	void Add(const T& Of) { S.insert(Of); }
	bool Contains(const T& Of) const { return S.count(Of) > 0; }
	int32 Num() const { return static_cast<int32>(S.size()); }
	bool IsEmpty() const { return S.empty(); }
	void Reset() { S.clear(); }
	void Empty() { S.clear(); }
	auto begin() const { return S.begin(); }
	auto end() const { return S.end(); }
};

template <class T> std::remove_reference_t<T>&& MoveTemp(T&& Of) { return static_cast<std::remove_reference_t<T>&&>(Of); }

struct FMath
{
	static double DegreesToRadians(double Of) { return Of * 3.14159265358979323846 / 180.0; }
	template <class T> static T Max3(T A, T B, T C) { return std::max(A, std::max(B, C)); }
	template <class A, class B> static auto Max(A X, B Y) { using T = std::common_type_t<A, B>; return static_cast<T>(X) > static_cast<T>(Y) ? static_cast<T>(X) : static_cast<T>(Y); }
	template <class A, class B> static auto Min(A X, B Y) { using T = std::common_type_t<A, B>; return static_cast<T>(X) < static_cast<T>(Y) ? static_cast<T>(X) : static_cast<T>(Y); }
	template <class A, class B, class C> static auto Clamp(A X, B Lo, C Hi) { using T = std::common_type_t<A, B, C>; return static_cast<T>(X) < static_cast<T>(Lo) ? static_cast<T>(Lo) : static_cast<T>(X) > static_cast<T>(Hi) ? static_cast<T>(Hi) : static_cast<T>(X); }
	template <class T> static T Abs(T X) { return X < T(0) ? -X : X; }
	template <class T> static T Square(T X) { return X * X; }
	static double Sin(double X) { return std::sin(X); }
	static double Cos(double X) { return std::cos(X); }
	static double Atan2(double Y, double X) { return std::atan2(Y, X); }
	static double Sqrt(double X) { return std::sqrt(X); }
	static double Pow(double X, double P) { return std::pow(X, P); }
	static double Fmod(double X, double P) { return std::fmod(X, P); }
	static double Frac(double X) { return X - std::floor(X); }
	template <class T, class U> static T Lerp(T A, T B, U K) { return static_cast<T>(A + (B - A) * K); }
	static double SmoothStep(double A, double B, double X) { const double K = std::clamp((X - A) / (B - A), 0.0, 1.0); return K * K * (3.0 - 2.0 * K); }
	static bool IsFinite(double X) { return std::isfinite(X); }
	static bool IsNearlyEqual(double A, double B, double By = 1.0e-8) { return std::abs(A - B) <= By; }
	static bool IsNearlyZero(double A, double By = 1.0e-8) { return std::abs(A) <= By; }
	static int32 CeilToInt32(double X) { return static_cast<int32>(std::ceil(X)); }
	static int32 CeilToInt(double X) { return static_cast<int32>(std::ceil(X)); }
	static int32 FloorToInt32(double X) { return static_cast<int32>(std::floor(X)); }
	static int32 FloorToInt(double X) { return static_cast<int32>(std::floor(X)); }
	static int32 RoundToInt32(double X) { return static_cast<int32>(std::floor(X + 0.5)); }
	static int32 RoundToInt(double X) { return static_cast<int32>(std::floor(X + 0.5)); }
	static double RoundToDouble(double X) { return std::floor(X + 0.5); }
	static double CeilToDouble(double X) { return std::ceil(X); }
	static double FloorToDouble(double X) { return std::floor(X); }
};

struct FVector2D
{
	double X = 0.0, Y = 0.0;
	static const FVector2D ZeroVector;
	constexpr FVector2D() = default;
	constexpr FVector2D(double InX, double InY) : X(InX), Y(InY) {}
	FVector2D operator+(const FVector2D& O) const { return { X + O.X, Y + O.Y }; }
	FVector2D operator-(const FVector2D& O) const { return { X - O.X, Y - O.Y }; }
	FVector2D operator*(double K) const { return { X * K, Y * K }; }
	FVector2D operator/(double K) const { return { X / K, Y / K }; }
	FVector2D& operator+=(const FVector2D& O) { X += O.X; Y += O.Y; return *this; }
	bool operator==(const FVector2D& O) const { return X == O.X && Y == O.Y; }
	double Size() const { return std::hypot(X, Y); }
	double SizeSquared() const { return X * X + Y * Y; }
	bool IsNearlyZero(double By = 1.0e-4) const { return std::abs(X) <= By && std::abs(Y) <= By; }
	FVector2D GetSafeNormal() const { const double L = Size(); return L > 1.0e-8 ? FVector2D(X / L, Y / L) : FVector2D(); }
	static double DistSquared(const FVector2D& A, const FVector2D& B) { return (A - B).SizeSquared(); }
	static double Distance(const FVector2D& A, const FVector2D& B) { return (A - B).Size(); }
	static double DotProduct(const FVector2D& A, const FVector2D& B) { return A.X * B.X + A.Y * B.Y; }
};
struct FVector { double X = 0.0, Y = 0.0, Z = 0.0; static const FVector ZeroVector; FVector() = default; FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {} };
inline const FVector2D FVector2D::ZeroVector;
inline const FVector FVector::ZeroVector;
struct FRotator { double Pitch = 0.0, Yaw = 0.0, Roll = 0.0; static const FRotator ZeroRotator; };
inline const FRotator FRotator::ZeroRotator;
struct FText { FString Words; static FText AsNumber(int32 N) { return { FString::FormatAsNumber(N) }; } static FText FromString(const FString& Of) { return { Of }; } const FString& ToString() const { return Words; } };
inline FVector2D operator*(double K, const FVector2D& P) { return P * K; }

struct FColor
{
	uint8 R = 0, G = 0, B = 0, A = 255;
	FColor() = default;
	FColor(uint8 InR, uint8 InG, uint8 InB, uint8 InA = 255) : R(InR), G(InG), B(InB), A(InA) {}
	static FColor FromHex(const FString& Hex)
	{
		const unsigned long V = std::wcstoul(*Hex, nullptr, 16);
		return FColor(static_cast<uint8>(V >> 16 & 255u), static_cast<uint8>(V >> 8 & 255u), static_cast<uint8>(V & 255u), 255);
	}
};
struct FLinearColor
{
	float R = 0.0f, G = 0.0f, B = 0.0f, A = 1.0f;
	constexpr FLinearColor() = default;
	constexpr FLinearColor(float InR, float InG, float InB, float InA = 1.0f) : R(InR), G(InG), B(InB), A(InA) {}
	explicit FLinearColor(const FColor& C) : R(Of(C.R)), G(Of(C.G)), B(Of(C.B)), A(static_cast<float>(C.A) / 255.0f) {}
	FLinearColor operator*(const FLinearColor& O) const { return { R * O.R, G * O.G, B * O.B, A * O.A }; }
	FLinearColor operator*(float K) const { return { R * K, G * K, B * K, A * K }; }
	FLinearColor operator+(const FLinearColor& O) const { return { R + O.R, G + O.G, B + O.B, A + O.A }; }
	FLinearColor operator-(const FLinearColor& O) const { return { R - O.R, G - O.G, B - O.B, A - O.A }; }
	FColor ToFColor(bool) const { return FColor(To(R), To(G), To(B), static_cast<uint8>(std::clamp(A, 0.0f, 1.0f) * 255.0f + 0.5f)); }
	static uint8 To(float V) { const double L = std::clamp(static_cast<double>(V), 0.0, 1.0); return static_cast<uint8>(255.0 * (L <= 0.0031308 ? L * 12.92 : 1.055 * std::pow(L, 1.0 / 2.4) - 0.055) + 0.5); }
	FLinearColor CopyWithNewOpacity(float InA) const { return { R, G, B, InA }; }
	static const FLinearColor White;
	static const FLinearColor Black;
	static const FLinearColor Transparent;
	static float Of(uint8 V) { const double S = V / 255.0; return static_cast<float>(S <= 0.04045 ? S / 12.92 : std::pow((S + 0.055) / 1.055, 2.4)); }
};
inline const FLinearColor FLinearColor::White(1.0f, 1.0f, 1.0f, 1.0f);
inline const FLinearColor FLinearColor::Black(0.0f, 0.0f, 0.0f, 1.0f);
inline const FLinearColor FLinearColor::Transparent(0.0f, 0.0f, 0.0f, 0.0f);

// (Unreal's second argument says whether threads share the count; std::shared_ptr's always may)
enum class ESPMode { NotThreadSafe, ThreadSafe };
template <class T, ESPMode = ESPMode::ThreadSafe> class TSharedPtr
{
public:
	std::shared_ptr<T> P;
	TSharedPtr() = default;
	TSharedPtr(std::shared_ptr<T> Of) : P(std::move(Of)) {}
	bool IsValid() const { return P != nullptr; }
	T* operator->() const { return P.get(); }
	T& operator*() const { return *P; }
	T* Get() const { return P.get(); }
};
template <class T> using TSharedRef = TSharedPtr<T>;
template <class T, class... A> TSharedPtr<T> MakeShared(A&&... Args) { return TSharedPtr<T>(std::make_shared<T>(std::forward<A>(Args)...)); }

/** One owner's pointer (the same header). The screens only pass it on, so what it points at may be unknown here. */
template <class T> class TUniquePtr
{
public:
	std::unique_ptr<T> P;
	TUniquePtr() = default;
	TUniquePtr(std::nullptr_t) {}
	explicit TUniquePtr(T* Of) : P(Of) {}
	bool IsValid() const { return P != nullptr; }
	T* operator->() const { return P.get(); }
	T& operator*() const { return *P; }
	T* Get() const { return P.get(); }
	explicit operator bool() const { return P != nullptr; }
};
template <class T, class... A> TUniquePtr<T> MakeUnique(A&&... Args) { return TUniquePtr<T>(new T(std::forward<A>(Args)...)); }

template <class T> class TWeakObjectPtr
{
public:
	T* P = nullptr;
	TWeakObjectPtr() = default;
	TWeakObjectPtr(T* Of) : P(Of) {}
	T* Get() const { return P; }
	bool IsValid() const { return P != nullptr; }
	T* operator->() const { return P; }
	explicit operator bool() const { return P != nullptr; }
};

/** The command line and the disk, as the run gives them. */
struct FCommandLine { static std::wstring Given; static const TCHAR* Get() { return Given.c_str(); } };
struct FParse
{
	static bool Param(const TCHAR* Line, const TCHAR* Word) { return (std::wstring(L" ") + Line + L" ").find(std::wstring(L" -") + Word + L" ") != std::wstring::npos; }
	static bool Value(const TCHAR* Line, const TCHAR* Word, FString& Out, bool = true)
	{
		const std::wstring All(Line);
		const size_t K = All.find(Word);
		if (K == std::wstring::npos) return false;
		const size_t From = K + std::wcslen(Word);
		Out = FString(All.substr(From, All.find(L' ', From) - From));
		return true;
	}
};
struct FPaths
{
	static std::wstring Content;
	static FString ProjectContentDir() { return FString(Content); }
	static FString EngineContentDir() { return FString(L"/nowhere"); }
	static bool FileExists(const FString& Name) { if (std::FILE* F = std::fopen(ShimNarrow(Name.S).c_str(), "rb")) { std::fclose(F); return true; } return false; }
};
struct FPlatformTime { static double Now; static double Seconds() { return Now; } };

class UObject { public: virtual ~UObject() = default; };
class UTexture2D : public UObject { public: std::string Name; };
class UTextureRenderTarget2D : public UObject { };
