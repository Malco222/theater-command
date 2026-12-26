// A small stand-in for Unreal's basic types, written by hand: enough to compile the campaign map's painter (CampaignGround
// and the files it reads), the pictures made of its paint (CampaignTextures) and the early making of both (GroundAhead), and
// to run them in the cloud. Not the engine: arithmetic and containers only. (That of the campaign map's cloud preview,
// with what the pictures and the threads need added.)
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <atomic>
#include <chrono>
#include <vector>
#include <unordered_map>
#include <strings.h>
typedef int8_t int8; typedef int16_t int16; typedef int32_t int32; typedef int64_t int64;
typedef uint8_t uint8; typedef uint16_t uint16; typedef uint32_t uint32; typedef uint64_t uint64;
typedef char TCHAR;
#define TEXT(x) x
#define INDEX_NONE (-1)
#define MAX_int32 0x7fffffff
#define MAX_flt 3.402823466e+38F
#define UE_PI 3.1415926535897932
#define PI 3.1415926535897932f
#define UE_DOUBLE_PI 3.14159265358979323846
#define UE_ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))
enum class EAllowShrinking { No, Yes };
#define UE_TWO_PI 6.28318530717958647692
#define UE_SMALL_NUMBER 1.e-8f
#define UE_KINDA_SMALL_NUMBER 1.e-4f
#define FORCEINLINE inline
#define check(x)
#define checkf(...)
#define ensure(x) (x)
#define DECLARE_LOG_CATEGORY_EXTERN(...)
#define UE_LOG(Cat, Level, Fmt, ...) do { std::fprintf(stderr, Fmt "\n", ##__VA_ARGS__); } while (0)
#define UE_BUILD_SHIPPING 0
#define TRACE_CPUPROFILER_EVENT_SCOPE(...)
#define CSV_SCOPED_TIMING_STAT(...)
enum EForceInit { ForceInit, ForceInitToZero };
template <class T> typename std::remove_reference<T>::type&& MoveTemp(T&& V) { return static_cast<typename std::remove_reference<T>::type&&>(V); }
template <class T> void Swap(T& A, T& B) { std::swap(A, B); }
template <class T> struct TNumericLimits { static T Max() { return std::numeric_limits<T>::max(); } static T Min() { return std::numeric_limits<T>::min(); } static T Lowest() { return std::numeric_limits<T>::lowest(); } };

template <class T> using TFunctionRef = std::function<T>;
template <class T> using TFunction = std::function<T>;
struct FDefaultAllocator {};
template <int N> struct TInlineAllocator {};
template <class T> struct ArrStore { using V = std::vector<T>; };
template <> struct ArrStore<bool> { using V = std::basic_string<uint8>; };
// (a list of yes and no keeps a byte for each, as Unreal's does)
struct FByteBool { uint8 V; FByteBool(bool B = false) : V(B) {} operator bool() const { return V != 0; } };
template <class T> struct ElemOf { using E = T; };
template <> struct ElemOf<bool> { using E = FByteBool; };
template <class T_, class A = FDefaultAllocator> struct TArray
{
	using T = typename ElemOf<T_>::E;
	std::vector<T> D;
	TArray() {}
	TArray(std::initializer_list<T> L) : D(L) {}
	template <class B> TArray(const TArray<T_, B>& O) : D(O.D) {}
	int32 Num() const { return (int32)D.size(); }
	bool IsEmpty() const { return D.empty(); }
	bool IsValidIndex(int32 I) const { return I >= 0 && I < Num(); }
	T* GetData() { return D.data(); }
	const T* GetData() const { return D.data(); }
	T& operator[](int64 I) { return D[(size_t)I]; }
	const T& operator[](int64 I) const { return D[(size_t)I]; }
	void SetNumUninitialized(int64 N) { D.resize((size_t)N); }
	void SetNum(int64 N) { D.resize((size_t)N); }
	template <class It> TArray(It From, It To) : D(From, To) {}
	void SetNumZeroed(int64 N) { D.resize((size_t)N); }
	void Init(const T& V, int64 N) { D.assign((size_t)N, V); }
	int32 Add(const T& V) { D.push_back(V); return Num() - 1; }
	int32 Add(T&& V) { D.push_back(std::move(V)); return Num() - 1; }
	template <class... X> int32 Emplace(X&&... V) { D.emplace_back(std::forward<X>(V)...); return Num() - 1; }
	template <class... X> T& Emplace_GetRef(X&&... V) { D.emplace_back(std::forward<X>(V)...); return D.back(); }
	T& AddDefaulted_GetRef() { D.emplace_back(); return D.back(); }
	int32 AddUnique(const T& V) { for (int32 I = 0; I < Num(); ++I) if (D[I] == V) return I; return Add(V); }
	void Append(const TArray& O) { D.insert(D.end(), O.D.begin(), O.D.end()); }
	void Reset(int32 = 0) { D.clear(); }
	void Empty(int32 = 0) { D.clear(); D.shrink_to_fit(); }
	void Reserve(int64 N) { D.reserve((size_t)N); }
	bool Contains(const T& V) const { return std::find(D.begin(), D.end(), V) != D.end(); }
	T& Last(int32 I = 0) { return D[D.size() - 1 - I]; }
	const T& Last(int32 I = 0) const { return D[D.size() - 1 - I]; }
	T Pop(EAllowShrinking) { return Pop(); } T Pop(bool = false) { T V = std::move(D.back()); D.pop_back(); return V; }
	template <class P> void Sort(P Pred) { std::stable_sort(D.begin(), D.end(), Pred); }
	void Sort() { std::stable_sort(D.begin(), D.end()); }
	template <class P> void HeapPush(const T& V, P Pred) { D.push_back(V); std::push_heap(D.begin(), D.end(), [&](const T& X_, const T& Y_) { return Pred(Y_, X_); }); }
	void HeapPush(const T& V) { D.push_back(V); std::push_heap(D.begin(), D.end(), [](const T& X_, const T& Y_) { return Y_ < X_; }); }
	template <class P> void HeapPop(T& Out, P Pred, ...) { std::pop_heap(D.begin(), D.end(), [&](const T& X_, const T& Y_) { return Pred(Y_, X_); }); Out = D.back(); D.pop_back(); }
	void HeapPop(T& Out) { std::pop_heap(D.begin(), D.end(), [](const T& X_, const T& Y_) { return Y_ < X_; }); Out = D.back(); D.pop_back(); }
	auto begin() { return D.begin(); } auto end() { return D.end(); }
	auto begin() const { return D.begin(); } auto end() const { return D.end(); }
	bool operator==(const TArray& O) const { return D == O.D; }
	void RemoveAtSwap(int32 I) { if (I != Num() - 1) D[I] = std::move(D.back()); D.pop_back(); }
	template <class P> bool ContainsByPredicate(P Is) const { return std::any_of(D.begin(), D.end(), Is); }
};
template <class T> struct TArrayView { T* P; int32 N; int32 Num() const { return N; } T& operator[](int32 I) const { return P[I]; } T* begin() const { return P; } T* end() const { return P + N; } };

namespace ESearchCase { enum Type { CaseSensitive, IgnoreCase }; }
struct FStringView_ { std::string S; };
struct FString
{
	std::string S;
	FString() {}
	FString(const char* C) : S(C ? C : "") {}
	FString(const std::string& C) : S(C) {}
	explicit FString(const FStringView_& V) : S(V.S) {}
	const char* operator*() const { return S.c_str(); }
	int32 Len() const { return (int32)S.size(); }
	bool IsEmpty() const { return S.empty(); }
	static bool Same(const std::string& A, const std::string& B) { return A.size() == B.size() && strcasecmp(A.c_str(), B.c_str()) == 0; }
	bool operator==(const FString& O) const { return Same(S, O.S); }
	bool operator==(const char* O) const { return Same(S, O); }
	bool operator!=(const FString& O) const { return !Same(S, O.S); }
	bool operator!=(const char* O) const { return !Same(S, O); }
	bool operator<(const FString& O) const { return strcasecmp(S.c_str(), O.S.c_str()) < 0; }
	FString operator+(const FString& O) const { return FString(S + O.S); }
	FString& operator+=(const FString& O) { S += O.S; return *this; }
	bool StartsWith(const FString& P) const { return S.size() >= P.S.size() && strncasecmp(S.c_str(), P.S.c_str(), P.S.size()) == 0; }
	bool EndsWith(const FString& P) const { return S.size() >= P.S.size() && strcasecmp(S.c_str() + S.size() - P.S.size(), P.S.c_str()) == 0; }
	bool Contains(const FString& P) const { return S.find(P.S) != std::string::npos; }
	bool Split(const FString& Mark, FString* L, FString* R) const { auto A = S.find(Mark.S); if (A == std::string::npos) return false; std::string X = S.substr(0, A), Y = S.substr(A + Mark.S.size()); if (L) L->S = X; if (R) R->S = Y; return true; }
	int32 ParseIntoArray(TArray<FString>& Out, const char* Mark, bool bCull = true) const { Out.Reset(); size_t A = 0, M = strlen(Mark); for (;;) { size_t B = S.find(Mark, A); std::string P = S.substr(A, B == std::string::npos ? B : B - A); if (!bCull || !P.empty()) Out.Add(FString(P)); if (B == std::string::npos) break; A = B + M; } return Out.Num(); }
	static FString Printf(const char* F, ...) { char B[4096]; va_list V; va_start(V, F); vsnprintf(B, sizeof B, F, V); va_end(V); return FString(B); }
	FString ToLower() const { FString O = *this; for (char& C : O.S) C = (char)tolower(C); return O; }
	void TrimStartAndEndInline() { *this = TrimStartAndEnd(); } void AppendChar(char C) { S += C; } bool Equals(const FString& O, ESearchCase::Type How) const { return How == ESearchCase::IgnoreCase ? Same(S, O.S) : S == O.S; }
	bool StartsWith(const FString& P, ESearchCase::Type How) const { return How == ESearchCase::IgnoreCase ? StartsWith(P) : S.compare(0, P.S.size(), P.S) == 0; }
	FString TrimStartAndEnd() const { size_t A = S.find_first_not_of(" \t\r\n"), B = S.find_last_not_of(" \t\r\n"); return A == std::string::npos ? FString() : FString(S.substr(A, B - A + 1)); }
	FStringView_ ToView() const { return { S }; }
};
inline FString operator+(const char* A, const FString& B) { return FString(std::string(A) + B.S); }
struct FName { std::string S; FName() {} FName(const char* C) : S(C) {} };
struct FStrLess { bool operator()(const FString& A, const FString& B) const { return A < B; } };
template <class K> struct TKeyLess { using T = std::less<K>; };
template <> struct TKeyLess<FString> { using T = FStrLess; };
template <class K, class V> struct TPair { K Key; V Value; TPair() {} TPair(const K& A, const V& B) : Key(A), Value(B) {} };
// (keeps the order things were added in, as Unreal's does while nothing is removed)
template <class K, class V> struct TMap
{
	std::vector<TPair<K, V>> D; std::map<K, size_t, typename TKeyLess<K>::T> At;
	V& Add(const K& Key, const V& Val) { auto I = At.find(Key); if (I != At.end()) { D[I->second].Value = Val; return D[I->second].Value; } At[Key] = D.size(); D.push_back({ Key, Val }); return D.back().Value; }
	V& Add(const K& Key) { return Add(Key, V()); }
	V* Find(const K& Key) { auto I = At.find(Key); return I == At.end() ? nullptr : &D[I->second].Value; }
	const V* Find(const K& Key) const { auto I = At.find(Key); return I == At.end() ? nullptr : &D[I->second].Value; }
	V& FindOrAdd(const K& Key) { V* F = Find(Key); return F ? *F : Add(Key, V()); }
	bool Contains(const K& Key) const { return At.count(Key) > 0; }
	void Remove(const K& Key) { auto I = At.find(Key); if (I == At.end()) return; D.erase(D.begin() + I->second); At.clear(); for (size_t N = 0; N < D.size(); ++N) At[D[N].Key] = N; }
	struct FAt { TMap* Of; size_t N; explicit operator bool() const { return N < Of->D.size(); } void operator++() { ++N; } const K& Key() const { return Of->D[N].Key; } V& Value() const { return Of->D[N].Value; } void RemoveCurrent() { Of->Remove(K(Of->D[N].Key)); --N; } };
	FAt CreateIterator() { return { this, 0 }; }
	V& operator[](const K& Key) { return *Find(Key); }
	const V& operator[](const K& Key) const { return *Find(Key); }
	int32 Num() const { return (int32)D.size(); }
	void Reset() { D.clear(); At.clear(); }
	auto begin() { return D.begin(); } auto end() { return D.end(); }
	auto begin() const { return D.begin(); } auto end() const { return D.end(); }
};
template <class K> struct TSet
{
	std::set<K, typename TKeyLess<K>::T> D;
	TSet() {} TSet(std::initializer_list<K> L) : D(L.begin(), L.end()) {} explicit TSet(const TArray<K>& L) : D(L.D.begin(), L.D.end()) {}
	void Add(const K& V) { D.insert(V); } bool Contains(const K& V) const { return D.count(V) > 0; } int32 Num() const { return (int32)D.size(); } void Reset() { D.clear(); }
	auto begin() const { return D.begin(); } auto end() const { return D.end(); }
};
enum class ESPMode { NotThreadSafe, ThreadSafe };
template <class T, ESPMode M = ESPMode::ThreadSafe> struct TSharedPtr : std::shared_ptr<T>
{
	using std::shared_ptr<T>::shared_ptr; TSharedPtr() {} TSharedPtr(const std::shared_ptr<T>& O) : std::shared_ptr<T>(O) {}
	bool IsValid() const { return this->get() != nullptr; } T* Get() const { return this->get(); } void Reset() { this->reset(); } TSharedPtr ToSharedRef() const { return *this; }
};
template <class T, ESPMode M = ESPMode::ThreadSafe> using TSharedRef = TSharedPtr<T, M>;
template <class T> struct TUniquePtr : std::unique_ptr<T> { using std::unique_ptr<T>::unique_ptr; T* Get() const { return this->get(); } bool IsValid() const { return this->get() != nullptr; } };
template <class T, class... A> TSharedPtr<T> MakeShared(A&&... V) { return TSharedPtr<T>(std::make_shared<T>(std::forward<A>(V)...)); }
template <class T, ESPMode M, class... A> TSharedPtr<T, M> MakeShared(A&&... V) { return TSharedPtr<T, M>(std::make_shared<T>(std::forward<A>(V)...)); }
template <class T> TSharedPtr<T> MakeShareable(T* P) { return TSharedPtr<T>(std::shared_ptr<T>(P)); }
template <class T, class... A> TUniquePtr<T> MakeUnique(A&&... V) { return TUniquePtr<T>(new T(std::forward<A>(V)...)); }

template <class R> struct TVec2 { R X, Y; TVec2() {} TVec2(EForceInit) : X(0), Y(0) {} TVec2(R A, R B) : X(A), Y(B) {} template <class Q> explicit TVec2(const TVec2<Q>& O) : X((R)O.X), Y((R)O.Y) {}
	TVec2 operator+(const TVec2& O) const { return { X + O.X, Y + O.Y }; } TVec2 operator-(const TVec2& O) const { return { X - O.X, Y - O.Y }; } TVec2 operator-() const { return { -X, -Y }; }
	TVec2 operator*(R S) const { return { X * S, Y * S }; } TVec2 operator/(R S) const { return { X / S, Y / S }; } friend TVec2 operator*(R S, const TVec2& V) { return V * S; }
	TVec2& operator+=(const TVec2& O) { X += O.X; Y += O.Y; return *this; } TVec2& operator-=(const TVec2& O) { X -= O.X; Y -= O.Y; return *this; } TVec2& operator*=(R S) { X *= S; Y *= S; return *this; }
	bool operator==(const TVec2& O) const { return X == O.X && Y == O.Y; }
	R operator|(const TVec2& O) const { return X * O.X + Y * O.Y; } R Size() const { return std::sqrt(X * X + Y * Y); } R SizeSquared() const { return X * X + Y * Y; } R Length() const { return Size(); }
	TVec2 GetSafeNormal() const { R L = Size(); return L > 1e-4 ? *this / L : TVec2(0, 0); }
	static R Distance(const TVec2& A, const TVec2& B) { return (A - B).Size(); } static R DistSquared(const TVec2& A, const TVec2& B) { return (A - B).SizeSquared(); }
	static R DotProduct(const TVec2& A, const TVec2& B) { return A.X * B.X + A.Y * B.Y; } static R CrossProduct(const TVec2& A, const TVec2& B) { return A.X * B.Y - A.Y * B.X; }
	static const TVec2 ZeroVector; };
template <class R> const TVec2<R> TVec2<R>::ZeroVector = TVec2<R>(0, 0);
using FVector2D = TVec2<double>; using FVector2f = TVec2<float>;
template <class R> struct TVec3 { R X, Y, Z; TVec3() {} explicit TVec3(R A) : X(A), Y(A), Z(A) {} TVec3(EForceInit) : X(0), Y(0), Z(0) {} TVec3(R A, R B, R C) : X(A), Y(B), Z(C) {} template <class Q> explicit TVec3(const TVec3<Q>& O) : X((R)O.X), Y((R)O.Y), Z((R)O.Z) {}
	TVec3 operator+(const TVec3& O) const { return { X + O.X, Y + O.Y, Z + O.Z }; } TVec3 operator-(const TVec3& O) const { return { X - O.X, Y - O.Y, Z - O.Z }; } TVec3 operator-() const { return { -X, -Y, -Z }; }
	TVec3 operator*(R S) const { return { X * S, Y * S, Z * S }; } TVec3 operator*(const TVec3& O) const { return { X * O.X, Y * O.Y, Z * O.Z }; } TVec3 operator/(R S) const { return { X / S, Y / S, Z / S }; } friend TVec3 operator*(R S, const TVec3& V) { return V * S; }
	TVec3& operator+=(const TVec3& O) { X += O.X; Y += O.Y; Z += O.Z; return *this; } TVec3& operator*=(R S) { X *= S; Y *= S; Z *= S; return *this; } TVec3& operator/=(R S) { return *this *= (R)1 / S; }
	TVec3& operator*=(const TVec3& O) { X *= O.X; Y *= O.Y; Z *= O.Z; return *this; }
	R operator|(const TVec3& O) const { return X * O.X + Y * O.Y + Z * O.Z; } R Size() const { return std::sqrt(*this | *this); } R SizeSquared() const { return *this | *this; } R Length() const { return Size(); }
	TVec3 GetSafeNormal() const { R L = Size(); return L > 1e-4 ? *this / L : TVec3(0, 0, 0); } bool Normalize() { R L = Size(); if (L > 1e-4) { *this /= L; return true; } return false; }
	static R DotProduct(const TVec3& A, const TVec3& B) { return A | B; } static TVec3 CrossProduct(const TVec3& A, const TVec3& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
	static R Distance(const TVec3& A, const TVec3& B) { return (A - B).Size(); }
	static const TVec3 ZeroVector, UpVector, OneVector; };
template <class R> const TVec3<R> TVec3<R>::ZeroVector = TVec3<R>(0, 0, 0);
template <class R> const TVec3<R> TVec3<R>::UpVector = TVec3<R>(0, 0, 1);
template <class R> const TVec3<R> TVec3<R>::OneVector = TVec3<R>(1, 1, 1);
using FVector = TVec3<double>; using FVector3f = TVec3<float>;
struct FIntPoint { int32 X, Y; FIntPoint() : X(0), Y(0) {} FIntPoint(int32 A, int32 B) : X(A), Y(B) {} bool operator==(const FIntPoint& O) const { return X == O.X && Y == O.Y; } };
struct FIntRect { FIntPoint Min, Max; FIntRect() {} FIntRect(int32 X0, int32 Y0, int32 X1, int32 Y1) : Min(X0, Y0), Max(X1, Y1) {} int32 Width() const { return Max.X - Min.X; } int32 Height() const { return Max.Y - Min.Y; } };
struct FBox2D { FVector2D Min, Max; bool bIsValid; FBox2D() : bIsValid(false) {} FBox2D(EForceInit) : Min(0, 0), Max(0, 0), bIsValid(false) {} FBox2D(const FVector2D& A, const FVector2D& B) : Min(A), Max(B), bIsValid(true) {}
	FBox2D& operator+=(const FVector2D& P) { if (bIsValid) { Min.X = std::min(Min.X, P.X); Min.Y = std::min(Min.Y, P.Y); Max.X = std::max(Max.X, P.X); Max.Y = std::max(Max.Y, P.Y); } else { Min = Max = P; bIsValid = true; } return *this; }
	FBox2D& operator+=(const FBox2D& B) { if (B.bIsValid) { *this += B.Min; *this += B.Max; } return *this; }
	bool IsInside(const FVector2D& P) const { return P.X > Min.X && P.X < Max.X && P.Y > Min.Y && P.Y < Max.Y; } FVector2D GetSize() const { return Max - Min; } FVector2D GetCenter() const { return (Min + Max) * 0.5; } 
	FBox2D ExpandBy(double W) const { return FBox2D(Min - FVector2D(W, W), Max + FVector2D(W, W)); } bool Intersect(const FBox2D& O) const { return !(Min.X > O.Max.X || O.Min.X > Max.X || Min.Y > O.Max.Y || O.Min.Y > Max.Y); } };

inline uint32 GetTypeHash(int32 V) { return (uint32)V; } inline uint32 GetTypeHash(uint32 V) { return V; } inline uint32 GetTypeHash(bool V) { return V; } inline uint32 GetTypeHash(double V) { uint64 U; memcpy(&U, &V, 8); return (uint32)(U ^ (U >> 32)); }
inline uint32 HashCombineFast(uint32 A, uint32 B) { return B + 0x9e3779b9u + (A << 6) + (A >> 2) + A * 31u; } inline uint32 HashCombine(uint32 A, uint32 B) { return HashCombineFast(A, B); }
struct FMath
{
	template <class T> static T Max(T A, T B) { return A >= B ? A : B; } template <class T> static T Min(T A, T B) { return A <= B ? A : B; }
	static double Max(double A, float B) { return Max<double>(A, B); } static double Max(float A, double B) { return Max<double>(A, B); } static double Min(double A, float B) { return Min<double>(A, B); } static double Min(float A, double B) { return Min<double>(A, B); }
	template <class T> static T Max3(T A, T B, T C) { return Max(Max(A, B), C); } template <class T> static T Min3(T A, T B, T C) { return Min(Min(A, B), C); }
	template <class T> static T Clamp(T V, T A, T B) { return Max(Min(V, B), A); } static double Clamp(double V, double A, double B) { return Max<double>(Min<double>(V, B), A); }
	template <class T> static T Abs(T V) { return V < 0 ? -V : V; } template <class T> static T Square(T V) { return V * V; } template <class T> static T Cube(T V) { return V * V * V; }
	template <class T, class U> static auto Lerp(const T& A, const T& B, const U& F) { return (T)(A + (B - A) * F); }
	template <class T> static T Sqrt(T V) { return std::sqrt(V); } template <class T> static T Sin(T V) { return std::sin(V); } template <class T> static T Cos(T V) { return std::cos(V); } template <class T> static T Atan(T V) { return std::atan(V); }
	template <class T> static T Log2(T V) { return std::log2(V); } template <class T> static T Exp(T V) { return std::exp(V); } template <class T> static T Tan(T V) { return std::tan(V); } template <class T> static T Asin(T V) { return std::asin(V); } template <class T> static T Acos(T V) { return std::acos(V); } template <class T> static T Loge(T V) { return std::log(V); }
	template <class T, class U> static auto Atan2(T A, U B) { return std::atan2(A, B); } template <class T, class U> static auto Pow(T A, U B) { return std::pow(A, (T)B); } template <class T, class U> static auto Fmod(T A, U B) { return std::fmod(A, B); }
	static int32 DivideAndRoundUp(int32 A, int32 B) { return (A + B - 1) / B; } static int32 FloorToInt(double V) { return (int32)std::floor(V); } static int32 FloorToInt32(double V) { return (int32)std::floor(V); } static int32 CeilToInt(double V) { return (int32)std::ceil(V); } static int32 CeilToInt32(double V) { return (int32)std::ceil(V); }
	static int32 RoundToInt(double V) { return (int32)std::floor(V + 0.5); } static int32 RoundToInt32(double V) { return (int32)std::floor(V + 0.5); } static int32 TruncToInt(double V) { return (int32)V; } static int32 TruncToInt32(double V) { return (int32)V; }
	static float FloorToFloat(float V) { return std::floor(V); } static float RoundToFloat(float V) { return std::floor(V + 0.5f); } static double RoundToDouble(double V) { return std::floor(V + 0.5); }
	static float Frac(float V) { return V - std::floor(V); } static double Frac(double V) { return V - std::floor(V); } static float Fractional(float V) { return V - std::trunc(V); }
	template <class T> static T Sign(T V) { return V > 0 ? T(1) : V < 0 ? T(-1) : T(0); }
	template <class T> static T SmoothStep(T A, T B, T X) { if (X < A) return 0; if (X >= B) return 1; const T F = (X - A) / (B - A); return F * F * (T(3) - T(2) * F); }
	static float SmoothStep(float A, float B, double X) { return (float)SmoothStep<double>(A, B, X); } static double SmoothStep(double A, double B, float X) { return SmoothStep<double>(A, B, X); }
	template <class T> static T DegreesToRadians(T V) { return V * T(UE_PI / 180.0); } template <class T> static T RadiansToDegrees(T V) { return V * T(180.0 / UE_PI); }
	static float FindDeltaAngleDegrees(float A, float B) { float D = B - A; while (D > 180) D -= 360; while (D < -180) D += 360; return D; }
	template <class T> static bool IsNearlyZero(T V, T E = T(1e-4)) { return Abs(V) <= E; } template <class T> static bool IsNearlyEqual(T A, T B, T E = T(1e-4)) { return Abs(A - B) <= E; }
	static bool IsFinite(double V) { return std::isfinite(V); }
	static float PerlinNoise1D(float X); static float PerlinNoise2D(const FVector2D& P); static float PerlinNoise3D(const FVector& P);
};
struct FLinearColor;
struct FColor { uint8 B, G, R, A; FColor() {} FColor(EForceInit) : B(0), G(0), R(0), A(0) {} constexpr FColor(uint8 r, uint8 g, uint8 b, uint8 a = 255) : B(b), G(g), R(r), A(a) {} static FColor FromHex(const FString& H) { std::string S = H.S; if (!S.empty() && S[0] == '#') S = S.substr(1); unsigned V = (unsigned)strtoul(S.c_str(), nullptr, 16); return S.size() == 8 ? FColor(V >> 24, V >> 16, V >> 8, V) : FColor(V >> 16, V >> 8, V); }
	bool operator==(const FColor& O) const { return R == O.R && G == O.G && B == O.B && A == O.A; } bool operator!=(const FColor& O) const { return !(*this == O); } static const FColor White, Black; };
struct FLinearColor { float R, G, B, A; FLinearColor() {} FLinearColor(EForceInit) : R(0), G(0), B(0), A(0) {} constexpr FLinearColor(float r, float g, float b, float a = 1.0f) : R(r), G(g), B(b), A(a) {}
	FLinearColor(const FColor& C); FLinearColor operator+(const FLinearColor& O) const { return { R + O.R, G + O.G, B + O.B, A + O.A }; } FLinearColor operator-(const FLinearColor& O) const { return { R - O.R, G - O.G, B - O.B, A - O.A }; } FLinearColor operator*(float S) const { return { R * S, G * S, B * S, A * S }; } FLinearColor operator*(const FLinearColor& O) const { return { R * O.R, G * O.G, B * O.B, A * O.A }; }
	FLinearColor& operator*=(float S) { R *= S; G *= S; B *= S; A *= S; return *this; } FLinearColor& operator+=(const FLinearColor& O) { R += O.R; G += O.G; B += O.B; A += O.A; return *this; }
	FColor ToFColor(bool bSRGB) const; FColor ToFColorSRGB() const { return ToFColor(true); } float GetLuminance() const { return R * 0.3f + G * 0.59f + B * 0.11f; } static FLinearColor LerpUsing(const FLinearColor& A, const FLinearColor& B, float F) { return A + (B - A) * F; }
	FLinearColor LinearRGBToHSV() const { const float Mn = std::min(std::min(R, G), B), Mx = std::max(std::max(R, G), B), D = Mx - Mn; const float H = Mx == Mn ? 0.0f : Mx == R ? fmodf((G - B) / D * 60.0f + 360.0f, 360.0f) : Mx == G ? (B - R) / D * 60.0f + 120.0f : (R - G) / D * 60.0f + 240.0f; return { H, Mx == 0 ? 0 : D / Mx, Mx, A }; }
	FLinearColor HSVToLinearRGB() const { const float H6 = R / 60.0f, Fl = floorf(H6), F = H6 - Fl; const float V[4] = { B, B * (1 - G), B * (1 - F * G), B * (1 - (1 - F) * G) }; static const uint32 S[6][3] = { { 0, 3, 1 }, { 2, 0, 1 }, { 1, 0, 3 }, { 1, 2, 0 }, { 3, 1, 0 }, { 0, 1, 2 } }; const uint32 I = ((uint32)Fl) % 6; return { V[S[I][0]], V[S[I][1]], V[S[I][2]], A }; }
	static const FLinearColor White, Black; };
struct FRandomStream { int32 Seed; explicit FRandomStream(int32 S = 0) : Seed(S) {} void Next() { Seed = (int32)((uint32)Seed * 196314165u + 907633515u); } float GetFraction() { Next(); uint32 V = 0x3F800000u | ((uint32)Seed >> 9); float F; memcpy(&F, &V, 4); return F - 1.0f; } float FRand() { return GetFraction(); } float FRandRange(float A, float B) { return A + (B - A) * GetFraction(); } int32 RandHelper(int32 N) { return N > 0 ? FMath::Min((int32)(GetFraction() * N), N - 1) : 0; } int32 RandRange(int32 A, int32 B) { return A + RandHelper(B - A + 1); } };
struct FMemory { static void* Memcpy(void* A, const void* B, size_t N) { return memcpy(A, B, N); } static int Memcmp(const void* A, const void* B, size_t N) { return memcmp(A, B, N); } static void* Malloc(size_t N) { return malloc(N); } static void Free(void* P) { free(P); } static void Memzero(void* P, size_t N) { memset(P, 0, N); } };
struct FCString { static const char* Strifind(const char* A, const char* B) { return strcasestr(A, B); } static int Stricmp(const char* A, const char* B) { return strcasecmp(A, B); } static float Atof(const char* C) { return (float)atof(C); } static double Atod(const char* C) { return atof(C); } static int32 Atoi(const char* C) { return atoi(C); } };
struct FPlatformTime { static double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); } };
extern std::string GCommandLine, GContentDir, GProjectDir;
struct FCommandLine { static const char* Get() { return GCommandLine.c_str(); } };
struct FParse { static bool Param(const char* L, const char* W) { std::string S = std::string(" ") + L + " ", M = std::string(" -") + W + " "; return S.find(M) != std::string::npos; } static bool Value(const char* L, const char* M, FString& Out, bool = true) { std::string S(L), K = std::string("-") + M; auto A = S.find(K); if (A == std::string::npos) return false; A += K.size(); auto B = S.find(' ', A); Out.S = S.substr(A, B == std::string::npos ? B : B - A); return true; }
	static bool Value(const char* L, const char* M, float& Out) { FString T; if (!Value(L, M, T)) return false; Out = (float)atof(*T); return true; } static bool Value(const char* L, const char* M, double& Out) { FString T; if (!Value(L, M, T)) return false; Out = atof(*T); return true; } static bool Value(const char* L, const char* M, int32& Out) { FString T; if (!Value(L, M, T)) return false; Out = atoi(*T); return true; } };
struct FPaths { static FString ProjectContentDir() { return GContentDir; } static FString ProjectDir() { return GProjectDir; } static FString ProjectSavedDir() { return FString("/tmp/no-saved"); } static bool FileExists(const FString& P) { return std::ifstream(P.S).good(); } static FString ConvertRelativePathToFull(const FString& P) { return P; } static FString GetPath(const FString& P) { return P.S.substr(0, P.S.rfind('/')); } static FString GetCleanFilename(const FString& P) { return P.S.substr(P.S.rfind('/') + 1); }
	template <class... X> static FString Combine(const FString& A, X&&... V) { std::string O = A.S; for (const FString& P : { FString(V)... }) { if (!O.empty() && O.back() != '/') O += '/'; O += P.S; } return O; } };
struct FFileHelper { enum class EEncodingOptions { ForceUTF8WithoutBOM }; static bool LoadFileToString(FString& Out, const char* P) { std::ifstream F(P, std::ios::binary); if (!F) return false; std::stringstream B; B << F.rdbuf(); Out.S = B.str(); return true; } static bool LoadFileToArray(TArray<uint8>& Out, const char* P, uint32 = 0) { std::ifstream F(P, std::ios::binary); if (!F) return false; Out.D.assign(std::istreambuf_iterator<char>(F), {}); return true; } static bool SaveStringToFile(const FString&, const char*, EEncodingOptions = {}) { return false; } };
enum { FILEREAD_Silent = 1 };
struct IFileManager { static IFileManager& Get() { static IFileManager M; return M; } bool FileExists(const char* P) { return FPaths::FileExists(P); } };
enum class EParallelForFlags { None = 0, BackgroundPriority = 1, Unbalanced = 2 }; inline EParallelForFlags operator|(EParallelForFlags A, EParallelForFlags B) { return (EParallelForFlags)((int)A | (int)B); }
/** As many threads as HANDS says (4 without it), new ones each time. */
template <class F> void ParallelFor(int32 N, F&& Fn, ...)
{
	static const int32 Hands = getenv("HANDS") ? atoi(getenv("HANDS")) : 4;
	const int32 T = std::min(Hands, std::max(1, N));
	if (T <= 1) { for (int32 I = 0; I < N; ++I) Fn(I); return; }
	std::atomic<int32> At{ 0 };
	std::vector<std::thread> W;
	for (int32 K = 0; K < T; ++K) W.emplace_back([&] { for (;;) { const int32 I = At++; if (I >= N) return; Fn(I); } });
	for (auto& X : W) X.join();
}
#define SIZE_T size_t
struct FChar { static bool IsWhitespace(char C) { return isspace((unsigned char)C) != 0; } };
extern bool GRunningGame;
inline bool IsRunningGame() { return GRunningGame; } inline bool IsRunningCommandlet() { return false; }
