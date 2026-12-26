// A small stand-in for Unreal's basic types, enough to compile the campaign map's own files (its data, ground, towns, camps,
// army pieces and troops) and to run them in the cloud: arithmetic, containers, files and JSON. Not the engine: nothing is
// drawn. Actors.h has the objects, components and meshes, which only keep what they are given; the headers that forward to
// these two are written by run.sh from forwards.txt.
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
typedef int8_t int8;
typedef int16_t int16;
typedef int32_t int32;
typedef int64_t int64;
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint64_t uint64;
typedef char TCHAR;
#define TEXT(x) x
#define INDEX_NONE (-1)
#define MAX_int32 0x7fffffff
#define MAX_flt 3.402823466e+38F
#define UE_PI 3.1415926535897932
#define PI 3.1415926535897932f
#define UE_DOUBLE_PI 3.14159265358979323846
#define UE_ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))
enum class EAllowShrinking
{
	No,
	Yes
};
#define UE_TWO_PI 6.28318530717958647692
#define UE_SMALL_NUMBER 1.e-8f
#define UE_KINDA_SMALL_NUMBER 1.e-4f
#define FORCEINLINE inline
#define check(x)
#define checkf(...)
#define ensure(x) (x)
#define DECLARE_LOG_CATEGORY_EXTERN(...)
#define UE_LOG(Cat, Level, Fmt, ...)                                                                                                                           \
	do {                                                                                                                                                       \
		std::fprintf(stderr, Fmt "\n", ##__VA_ARGS__);                                                                                                         \
	} while (0)
#define UE_BUILD_SHIPPING 0
#define TRACE_CPUPROFILER_EVENT_SCOPE(...)
#define CSV_SCOPED_TIMING_STAT(...)
enum EForceInit
{
	ForceInit,
	ForceInitToZero
};
template <class T> typename std::remove_reference<T>::type&& MoveTemp(T&& V) { return static_cast<typename std::remove_reference<T>::type&&>(V); }
template <class T> void Swap(T& A, T& B) { std::swap(A, B); }
template <class T> struct TNumericLimits
{
	static T Max() { return std::numeric_limits<T>::max(); }
	static T Min() { return std::numeric_limits<T>::min(); }
	static T Lowest() { return std::numeric_limits<T>::lowest(); }
};

template <class T> using TFunctionRef = std::function<T>;
template <class T> using TFunction = std::function<T>;
struct FDefaultAllocator
{
};
template <int N> struct TInlineAllocator
{
};
template <class T> struct ArrStore
{
	using V = std::vector<T>;
};
template <> struct ArrStore<bool>
{
	using V = std::basic_string<uint8>;
};
// (a list of yes and no keeps a byte for each, as Unreal's does)
struct FByteBool
{
	uint8 V;
	FByteBool(bool B = false) : V(B) {}
	operator bool() const { return V != 0; }
};
template <class T> struct ElemOf
{
	using E = T;
};
template <> struct ElemOf<bool>
{
	using E = FByteBool;
};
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
	void SetNumZeroed(int64 N) { D.resize((size_t)N); }
	void Init(const T& V, int64 N) { D.assign((size_t)N, V); }
	int32 Add(const T& V)
	{
		D.push_back(V);
		return Num() - 1;
	}
	int32 Add(T&& V)
	{
		D.push_back(std::move(V));
		return Num() - 1;
	}
	template <class... X> int32 Emplace(X&&... V)
	{
		D.emplace_back(std::forward<X>(V)...);
		return Num() - 1;
	}
	template <class... X> T& Emplace_GetRef(X&&... V)
	{
		D.emplace_back(std::forward<X>(V)...);
		return D.back();
	}
	T& AddDefaulted_GetRef()
	{
		D.emplace_back();
		return D.back();
	}
	int32 IndexOfByKey(const T& V) const
	{
		for (int32 I = 0; I < Num(); ++I)
			if (D[I] == V) return I;
		return INDEX_NONE;
	}
	template <class P> int32 IndexOfByPredicate(P Q) const
	{
		for (int32 I = 0; I < Num(); ++I)
			if (Q(D[I])) return I;
		return INDEX_NONE;
	}
	template <class P> const T* FindByPredicate(P Q) const
	{
		for (const T& V : D)
			if (Q(V)) return &V;
		return nullptr;
	}
	template <class P> T* FindByPredicate(P Q)
	{
		for (T& V : D)
			if (Q(V)) return &V;
		return nullptr;
	}
	template <class P> bool ContainsByPredicate(P Q) const { return FindByPredicate(Q) != nullptr; }
	void RemoveAt(int32 I, int32 N = 1) { D.erase(D.begin() + I, D.begin() + I + N); }
	void RemoveAtSwap(int32 I, EAllowShrinking = EAllowShrinking::Yes)
	{
		D[I] = D.back();
		D.pop_back();
	}
	int32 AddDefaulted(int32 N = 1)
	{
		D.resize(D.size() + N);
		return Num() - N;
	}
	int32 AddUninitialized(int32 N = 1) { return AddDefaulted(N); }
	int32 AddZeroed(int32 N = 1) { return AddDefaulted(N); }
	void Append(const T* From, int64 N) { D.insert(D.end(), From, From + N); }
	int32 Remove(const T& V)
	{
		const auto E = std::remove(D.begin(), D.end(), V);
		const int32 N = (int32)(D.end() - E);
		D.erase(E, D.end());
		return N;
	}
	void Append(std::initializer_list<T> L) { D.insert(D.end(), L.begin(), L.end()); }
	void Insert(const T& V, int32 I) { D.insert(D.begin() + I, V); }
	void Insert(const TArray& V, int32 I) { D.insert(D.begin() + I, V.D.begin(), V.D.end()); }
	template <class P> int32 RemoveAll(P Q)
	{
		const auto E = std::remove_if(D.begin(), D.end(), Q);
		const int32 N = (int32)(D.end() - E);
		D.erase(E, D.end());
		return N;
	}
	int64 GetAllocatedSize() const { return (int64)(D.capacity() * sizeof(T)); }
	void Shrink() {}
	int32 Max() const { return (int32)D.capacity(); }
	template <class Q> void Append(const Q& O)
	{
		for (const auto& V : O) D.push_back(V);
	}
	int32 Add_(const TArray& O)
	{
		Append(O);
		return Num() - 1;
	}
	int32 AddUnique(const T& V)
	{
		for (int32 I = 0; I < Num(); ++I)
			if (D[I] == V) return I;
		return Add(V);
	}
	void Append(const TArray& O) { D.insert(D.end(), O.D.begin(), O.D.end()); }
	void Reset(int32 = 0) { D.clear(); }
	void Empty(int32 = 0)
	{
		D.clear();
		D.shrink_to_fit();
	}
	void Reserve(int64 N) { D.reserve((size_t)N); }
	bool Contains(const T& V) const { return std::find(D.begin(), D.end(), V) != D.end(); }
	T& Last(int32 I = 0) { return D[D.size() - 1 - I]; }
	const T& Last(int32 I = 0) const { return D[D.size() - 1 - I]; }
	T Pop(EAllowShrinking) { return Pop(); }
	T Pop(bool = false)
	{
		T V = std::move(D.back());
		D.pop_back();
		return V;
	}
	template <class P> void Sort(P Pred) { std::stable_sort(D.begin(), D.end(), Pred); }
	void Sort() { std::stable_sort(D.begin(), D.end()); }
	template <class P> void StableSort(P Pred) { std::stable_sort(D.begin(), D.end(), Pred); }
	template <class P> TArray FilterByPredicate(P Pred) const
	{
		TArray Out;
		for (const T& V : D)
			if (Pred(V)) Out.D.push_back(V);
		return Out;
	}
	template <class P> void HeapPush(const T& V, P Pred)
	{
		D.push_back(V);
		std::push_heap(D.begin(), D.end(), [&](const T& X_, const T& Y_) { return Pred(Y_, X_); });
	}
	void HeapPush(const T& V)
	{
		D.push_back(V);
		std::push_heap(D.begin(), D.end(), [](const T& X_, const T& Y_) { return Y_ < X_; });
	}
	template <class P> void HeapPop(T& Out, P Pred, ...)
	{
		std::pop_heap(D.begin(), D.end(), [&](const T& X_, const T& Y_) { return Pred(Y_, X_); });
		Out = D.back();
		D.pop_back();
	}
	void HeapPop(T& Out)
	{
		std::pop_heap(D.begin(), D.end(), [](const T& X_, const T& Y_) { return Y_ < X_; });
		Out = D.back();
		D.pop_back();
	}
	auto begin() { return D.begin(); }
	auto end() { return D.end(); }
	auto begin() const { return D.begin(); }
	auto end() const { return D.end(); }
	bool operator==(const TArray& O) const { return D == O.D; }
};
template <class T> struct TConstArrayView
{
	const T* P = nullptr;
	int32 N = 0;
	TConstArrayView() {}
	TConstArrayView(const T* A, int32 B) : P(A), N(B) {}
	template <size_t K> TConstArrayView(const T (&A)[K]) : P(A), N((int32)K) {}
	template <class A> TConstArrayView(const TArray<T, A>& O) : P(O.GetData()), N(O.Num()) {}
	int32 Num() const { return N; }
	const T& operator[](int32 I) const { return P[I]; }
	const T* begin() const { return P; }
	const T* end() const { return P + N; }
	bool IsValidIndex(int32 I) const { return I >= 0 && I < N; }
};
template <class T> struct TArrayView
{
	T* P;
	int32 N;
	int32 Num() const { return N; }
	T& operator[](int32 I) const { return P[I]; }
	T* begin() const { return P; }
	T* end() const { return P + N; }
};

struct FStringView_
{
	std::string S;
};
namespace ESearchCase { enum Type { CaseSensitive, IgnoreCase }; }
namespace ESearchDir { enum Type { FromStart, FromEnd }; }
struct FChar
{
	static bool IsDigit(char C) { return C >= '0' && C <= '9'; }
};
struct FString
{
	std::string S;
	int32 Find(const char* What, ESearchCase::Type = ESearchCase::CaseSensitive, ESearchDir::Type = ESearchDir::FromStart, int32 From = 0) const
	{
		const size_t P = S.find(What, (size_t)std::max(0, From));
		return P == std::string::npos ? -1 : (int32)P;
	}
	FString() {}
	FString(const char* C) : S(C ? C : "") {}
	FString(const std::string& C) : S(C) {}
	explicit FString(const FStringView_& V) : S(V.S) {}
	const char* operator*() const { return S.c_str(); }
	int32 Len() const { return (int32)S.size(); }
	static FString FromInt(int64 V) { return FString(std::to_string(V)); }
	bool FindChar(char C, int32& O) const
	{
		const size_t P = S.find(C);
		O = P == std::string::npos ? -1 : (int32)P;
		return P != std::string::npos;
	}
	void LeftInline(int32 N, EAllowShrinking = EAllowShrinking::No) { S = S.substr(0, std::max(0, N)); }
	bool RemoveFromEnd(const FString& P)
	{
		if (!EndsWith(P)) return false;
		S.resize(S.size() - P.S.size());
		return true;
	}
	bool IsNumeric() const { return !S.empty() && S.find_first_not_of("0123456789.+-") == std::string::npos; }
	FString operator/(const FString& O) const { return FString(S + (S.empty() || S.back() == '/' ? "" : "/") + O.S); }
	void AppendInt(int32 V) { S += std::to_string(V); }
	FString Left(int32 N) const { return FString(S.substr(0, std::max(0, N))); }
	FString LeftChop(int32 N) const { return FString(S.substr(0, S.size() - std::min<size_t>(S.size(), std::max(0, N)))); }
	FString Mid(int32 A, int32 N = 1 << 30) const { return A >= Len() ? FString() : FString(S.substr(A, N)); }
	FString Right(int32 N) const { return N >= Len() ? *this : FString(S.substr(S.size() - N)); }
	void Reset(int32 = 0) { S.clear(); }
	char operator[](int32 K) const { return S[K]; }
	FString& operator+=(char C)
	{
		S += C;
		return *this;
	}
	void AppendChar(char C) { S += C; }
	FString Replace(const char* A, const char* B) const
	{
		std::string O = S;
		size_t P = 0, L = strlen(A), M = strlen(B);
		while ((P = O.find(A, P)) != std::string::npos)
		{
			O.replace(P, L, B);
			P += M;
		}
		return FString(O);
	}
	bool IsEmpty() const { return S.empty(); }
	static bool Same(const std::string& A, const std::string& B) { return A.size() == B.size() && strcasecmp(A.c_str(), B.c_str()) == 0; }
	bool operator==(const FString& O) const { return Same(S, O.S); }
	bool operator==(const char* O) const { return Same(S, O); }
	bool operator!=(const FString& O) const { return !Same(S, O.S); }
	bool operator!=(const char* O) const { return !Same(S, O); }
	bool operator<(const FString& O) const { return strcasecmp(S.c_str(), O.S.c_str()) < 0; }
	FString operator+(const FString& O) const { return FString(S + O.S); }
	FString& operator+=(const FString& O)
	{
		S += O.S;
		return *this;
	}
	bool StartsWith(const FString& P) const { return S.size() >= P.S.size() && strncasecmp(S.c_str(), P.S.c_str(), P.S.size()) == 0; }
	bool EndsWith(const FString& P) const { return S.size() >= P.S.size() && strcasecmp(S.c_str() + S.size() - P.S.size(), P.S.c_str()) == 0; }
	bool Contains(const FString& P) const { return S.find(P.S) != std::string::npos; }
	bool Split(const FString& Mark, FString* L, FString* R) const
	{
		auto A = S.find(Mark.S);
		if (A == std::string::npos) return false;
		std::string X = S.substr(0, A), Y = S.substr(A + Mark.S.size());
		if (L) L->S = X;
		if (R) R->S = Y;
		return true;
	}
	int32 ParseIntoArray(TArray<FString>& Out, const char* Mark, bool bCull = true) const
	{
		Out.Reset();
		size_t A = 0, M = strlen(Mark);
		for (;;)
		{
			size_t B = S.find(Mark, A);
			std::string P = S.substr(A, B == std::string::npos ? B : B - A);
			if (!bCull || !P.empty()) Out.Add(FString(P));
			if (B == std::string::npos) break;
			A = B + M;
		}
		return Out.Num();
	}
	static FString Printf(const char* F, ...)
	{
		char B[4096];
		va_list V;
		va_start(V, F);
		vsnprintf(B, sizeof B, F, V);
		va_end(V);
		return FString(B);
	}
	FString ToUpper() const
	{
		FString O = *this;
		for (char& C : O.S) C = (char)toupper(C);
		return O;
	}
	FString ToLower() const
	{
		FString O = *this;
		for (char& C : O.S) C = (char)tolower(C);
		return O;
	}
	FString TrimStartAndEnd() const
	{
		size_t A = S.find_first_not_of(" \t\r\n"), B = S.find_last_not_of(" \t\r\n");
		return A == std::string::npos ? FString() : FString(S.substr(A, B - A + 1));
	}
	FStringView_ ToView() const { return {S}; }
};
inline FString operator+(const char* A, const FString& B) { return FString(std::string(A) + B.S); }
struct FName
{
	std::string S;
	FName() {}
	FName(const char* C) : S(C) {}
};
struct FStrLess
{
	bool operator()(const FString& A, const FString& B) const { return A < B; }
};
template <class K> struct TKeyLess
{
	using T = std::less<K>;
};
template <> struct TKeyLess<FString>
{
	using T = FStrLess;
};
template <class K, class V> struct TPair
{
	K Key;
	V Value;
};
// (keeps the order things were added in, as Unreal's does while nothing is removed)
template <class K, class V> struct TMap
{
	std::vector<TPair<K, V>> D;
	std::map<K, size_t, typename TKeyLess<K>::T> At;
	TMap() {}
	TMap(std::initializer_list<TPair<K, V>> L)
	{
		for (const auto& E : L) Add(E.Key, E.Value);
	}
	V& Add(const K& Key, const V& Val)
	{
		auto I = At.find(Key);
		if (I != At.end())
		{
			D[I->second].Value = Val;
			return D[I->second].Value;
		}
		At[Key] = D.size();
		D.push_back({Key, Val});
		return D.back().Value;
	}
	V& Add(const K& Key) { return Add(Key, V()); }
	bool OrderIndependentCompareEqual(const TMap& O) const
	{
		if (D.size() != O.D.size()) return false;
		for (const auto& E : D)
		{
			const V* Theirs = O.Find(E.Key);
			if (!Theirs || !(*Theirs == E.Value)) return false;
		}
		return true;
	}
	V* Find(const K& Key)
	{
		auto I = At.find(Key);
		return I == At.end() ? nullptr : &D[I->second].Value;
	}
	const V* Find(const K& Key) const
	{
		auto I = At.find(Key);
		return I == At.end() ? nullptr : &D[I->second].Value;
	}
	V& FindOrAdd(const K& Key)
	{
		V* F = Find(Key);
		return F ? *F : Add(Key, V());
	}
	bool Contains(const K& Key) const { return At.count(Key) > 0; }
	V& operator[](const K& Key) { return *Find(Key); }
	const V& operator[](const K& Key) const { return *Find(Key); }
	int32 Num() const { return (int32)D.size(); }
	void GetKeys(TArray<K>& O) const
	{
		O.Reset();
		for (auto& E : D) O.Add(E.Key);
	}
	template <class S> void GetKeys(S& O) const
	{
		O.Reset();
		for (auto& E : D) O.Add(E.Key);
	}
	struct TWalk
	{
		TMap* Of;
		size_t P = 0;
		bool bTaken = false; // (what stood here is out, and the next stands in its place)
		explicit operator bool() const { return P < Of->D.size(); }
		const K& Key() const { return Of->D[P].Key; }
		V& Value() const { return Of->D[P].Value; }
		TWalk& operator++()
		{
			P += bTaken ? 0 : 1;
			bTaken = false;
			return *this;
		}
		void RemoveCurrent()
		{
			Of->Remove(K(Key()));
			bTaken = true;
		}
	};
	TWalk CreateIterator() { return TWalk{this}; }
	const V& FindChecked(const K& Key) const { return *Find(Key); }
	V& FindChecked(const K& Key) { return *Find(Key); }
	V FindRef(const K& Key) const
	{
		const V* F = Find(Key);
		return F ? *F : V();
	}
	bool RemoveAndCopyValue(const K& Key, V& O)
	{
		V* F = Find(Key);
		if (!F) return false;
		O = *F;
		Remove(Key);
		return true;
	}
	int32 Remove(const K& Key)
	{
		auto I = At.find(Key);
		if (I == At.end()) return 0;
		const size_t P = I->second;
		At.erase(I);
		D.erase(D.begin() + P);
		for (auto& E : At)
			if (E.second > P) --E.second;
		return 1;
	}
	void Empty(int32 = 0) { Reset(); }
	bool IsEmpty() const { return D.empty(); }
	void Reserve(int32) {}
	void Reset()
	{
		D.clear();
		At.clear();
	}
	auto begin() { return D.begin(); }
	auto end() { return D.end(); }
	auto begin() const { return D.begin(); }
	auto end() const { return D.end(); }
};
template <class K> struct TSet
{
	std::set<K, typename TKeyLess<K>::T> D;
	TSet() {}
	TSet(std::initializer_list<K> L) : D(L.begin(), L.end()) {}
	explicit TSet(const TArray<K>& L) : D(L.D.begin(), L.D.end()) {}
	void Add(const K& V) { D.insert(V); }
	bool Contains(const K& V) const { return D.count(V) > 0; }
	int32 Num() const { return (int32)D.size(); }
	void Reset() { D.clear(); }
	auto begin() const { return D.begin(); }
	auto end() const { return D.end(); }
};
enum class ESPMode
{
	NotThreadSafe,
	ThreadSafe
};
template <class T, ESPMode M = ESPMode::ThreadSafe> struct TSharedPtr : std::shared_ptr<T>
{
	using std::shared_ptr<T>::shared_ptr;
	TSharedPtr() {}
	TSharedPtr(const std::shared_ptr<T>& O) : std::shared_ptr<T>(O) {}
	bool IsValid() const { return this->get() != nullptr; }
	T* Get() const { return this->get(); }
	void Reset() { this->reset(); }
};
template <class T, ESPMode M = ESPMode::ThreadSafe> using TSharedRef = TSharedPtr<T, M>;
template <class T> struct TUniquePtr : std::unique_ptr<T>
{
	using std::unique_ptr<T>::unique_ptr;
	T* Get() const { return this->get(); }
	bool IsValid() const { return this->get() != nullptr; }
};
template <class T, ESPMode M = ESPMode::ThreadSafe, class... A> TSharedPtr<T> MakeShared(A&&... V)
{
	return TSharedPtr<T>(std::make_shared<T>(std::forward<A>(V)...));
}
template <class T> TSharedPtr<T> MakeShareable(T* P) { return TSharedPtr<T>(std::shared_ptr<T>(P)); }
template <class T, class... A> TUniquePtr<T> MakeUnique(A&&... V) { return TUniquePtr<T>(new T(std::forward<A>(V)...)); }

template <class R> struct TVec2
{
	R X, Y;
	TVec2() {}
	TVec2(EForceInit) : X(0), Y(0) {}
	TVec2(R A, R B) : X(A), Y(B) {}
	template <class Q> explicit TVec2(const TVec2<Q>& O) : X((R)O.X), Y((R)O.Y) {}
	TVec2 operator+(const TVec2& O) const { return {X + O.X, Y + O.Y}; }
	TVec2 operator-(const TVec2& O) const { return {X - O.X, Y - O.Y}; }
	TVec2 operator-() const { return {-X, -Y}; }
	TVec2 operator*(R S) const { return {X * S, Y * S}; }
	TVec2 operator/(R S) const { return {X / S, Y / S}; }
	friend TVec2 operator*(R S, const TVec2& V) { return V * S; }
	TVec2& operator+=(const TVec2& O)
	{
		X += O.X;
		Y += O.Y;
		return *this;
	}
	TVec2& operator-=(const TVec2& O)
	{
		X -= O.X;
		Y -= O.Y;
		return *this;
	}
	TVec2& operator/=(R S)
	{
		X /= S;
		Y /= S;
		return *this;
	}
	TVec2& operator*=(R S)
	{
		X *= S;
		Y *= S;
		return *this;
	}
	bool operator==(const TVec2& O) const { return X == O.X && Y == O.Y; }
	R operator|(const TVec2& O) const { return X * O.X + Y * O.Y; }
	R Size() const { return std::sqrt(X * X + Y * Y); }
	R SizeSquared() const { return X * X + Y * Y; }
	R Length() const { return Size(); }
	TVec2 GetSafeNormal() const
	{
		R L = Size();
		return L > 1e-4 ? *this / L : TVec2(0, 0);
	}
	static R Distance(const TVec2& A, const TVec2& B) { return (A - B).Size(); }
	TVec2 GetRotated(R Degrees) const
	{
		const R A = Degrees * R(3.14159265358979323846 / 180.0), C = std::cos(A), S = std::sin(A);
		return TVec2(C * X - S * Y, S * X + C * Y);
	}
	bool Equals(const TVec2& O, R E = R(1e-4)) const { return std::fabs(X - O.X) <= E && std::fabs(Y - O.Y) <= E; }
	static R DistSquared(const TVec2& A, const TVec2& B) { return (A - B).SizeSquared(); }
	static R DotProduct(const TVec2& A, const TVec2& B) { return A.X * B.X + A.Y * B.Y; }
	static R CrossProduct(const TVec2& A, const TVec2& B) { return A.X * B.Y - A.Y * B.X; }
	bool IsNearlyZero(R E = R(1e-4)) const { return std::fabs(X) <= E && std::fabs(Y) <= E; }
	bool Normalize()
	{
		const R L = Size();
		if (L > 1e-4)
		{
			*this = *this / L;
			return true;
		}
		return false;
	}
	static const TVec2 ZeroVector;
};
template <class R> const TVec2<R> TVec2<R>::ZeroVector = TVec2<R>(0, 0);
using FVector2D = TVec2<double>;
using FVector2f = TVec2<float>;
template <class R> struct TVec3
{
	R X, Y, Z;
	TVec3() {}
	explicit TVec3(R A) : X(A), Y(A), Z(A) {}
	TVec3(EForceInit) : X(0), Y(0), Z(0) {}
	TVec3(R A, R B, R C) : X(A), Y(B), Z(C) {}
	template <class Q> explicit TVec3(const TVec3<Q>& O) : X((R)O.X), Y((R)O.Y), Z((R)O.Z) {}
	TVec3 operator+(const TVec3& O) const { return {X + O.X, Y + O.Y, Z + O.Z}; }
	TVec3 operator-(const TVec3& O) const { return {X - O.X, Y - O.Y, Z - O.Z}; }
	TVec3 operator-() const { return {-X, -Y, -Z}; }
	TVec3 operator*(R S) const { return {X * S, Y * S, Z * S}; }
	TVec3 operator*(const TVec3& O) const { return {X * O.X, Y * O.Y, Z * O.Z}; }
	TVec3 operator/(R S) const { return {X / S, Y / S, Z / S}; }
	friend TVec3 operator*(R S, const TVec3& V) { return V * S; }
	TVec3& operator+=(const TVec3& O)
	{
		X += O.X;
		Y += O.Y;
		Z += O.Z;
		return *this;
	}
	TVec3& operator*=(R S)
	{
		X *= S;
		Y *= S;
		Z *= S;
		return *this;
	}
	TVec3& operator/=(R S) { return *this *= (R)1 / S; }
	TVec3& operator*=(const TVec3& O)
	{
		X *= O.X;
		Y *= O.Y;
		Z *= O.Z;
		return *this;
	}
	R operator|(const TVec3& O) const { return X * O.X + Y * O.Y + Z * O.Z; }
	R Size() const { return std::sqrt(*this | *this); }
	R SizeSquared() const { return *this | *this; }
	R Length() const { return Size(); }
	TVec3 GetSafeNormal() const
	{
		R L = Size();
		return L > 1e-4 ? *this / L : TVec3(0, 0, 0);
	}
	bool Normalize()
	{
		R L = Size();
		if (L > 1e-4)
		{
			*this /= L;
			return true;
		}
		return false;
	}
	static R DotProduct(const TVec3& A, const TVec3& B) { return A | B; }
	static TVec3 CrossProduct(const TVec3& A, const TVec3& B) { return {A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X}; }
	static R Distance(const TVec3& A, const TVec3& B) { return (A - B).Size(); }
	static const TVec3 ZeroVector, UpVector, OneVector, ForwardVector, RightVector;
	TVec3 operator^(const TVec3& O) const { return CrossProduct(*this, O); }
	bool IsNearlyZero(R E = R(1e-4)) const { return std::fabs(X) <= E && std::fabs(Y) <= E && std::fabs(Z) <= E; }
	bool Equals(const TVec3& O, R E = R(1e-4)) const { return (*this - O).IsNearlyZero(E); }
	bool operator==(const TVec3& O) const { return X == O.X && Y == O.Y && Z == O.Z; }
	bool operator!=(const TVec3& O) const { return !(*this == O); }
	R Size2D() const { return std::sqrt(X * X + Y * Y); }
	static R DistSquared(const TVec3& A, const TVec3& B) { return (A - B).SizeSquared(); }
	static R DistSquared2D(const TVec3& A, const TVec3& B) { return (A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y); }
	void FindBestAxisVectors(TVec3& A1, TVec3& A2) const
	{
		const R NX = std::fabs(X), NY = std::fabs(Y), NZ = std::fabs(Z);
		A1 = NZ > NX && NZ > NY ? TVec3(1, 0, 0) : TVec3(0, 0, 1);
		A1 = (A1 - *this * DotProduct(A1, *this)).GetSafeNormal();
		A2 = CrossProduct(A1, *this);
	}
	TVec3& operator-=(const TVec3& O)
	{
		X -= O.X;
		Y -= O.Y;
		Z -= O.Z;
		return *this;
	}
	TVec3 GetSafeNormal2D() const { return TVec3(X, Y, 0).GetSafeNormal(); }
	R GetMax() const { return std::max(X, std::max(Y, Z)); }
	TVec3(const TVec2<R>& V, R C) : X(V.X), Y(V.Y), Z(C) {}
	static R Dist(const TVec3& A, const TVec3& B) { return (A - B).Size(); }
	static R Dist2D(const TVec3& A, const TVec3& B) { return (A - B).Size2D(); }
	R SizeSquared2D() const { return X * X + Y * Y; }
	R& operator[](int32 K) { return (&X)[K]; }
	R operator[](int32 K) const { return (&X)[K]; }
	bool IsZero() const { return X == 0 && Y == 0 && Z == 0; }
	TVec3 RotateAngleAxis(R Degrees, const TVec3& Axis) const
	{
		const R A = Degrees * R(3.14159265358979323846 / 180.0), C = std::cos(A), S = std::sin(A);
		return *this * C + CrossProduct(Axis, *this) * S + Axis * (DotProduct(Axis, *this) * (1 - C));
	}
	TVec3 GetAbs() const { return {std::fabs(X), std::fabs(Y), std::fabs(Z)}; }
};
template <class R> const TVec3<R> TVec3<R>::ZeroVector = TVec3<R>(0, 0, 0);
template <class R> const TVec3<R> TVec3<R>::UpVector = TVec3<R>(0, 0, 1);
template <class R> const TVec3<R> TVec3<R>::OneVector = TVec3<R>(1, 1, 1);
template <class R> const TVec3<R> TVec3<R>::ForwardVector = TVec3<R>(1, 0, 0);
template <class R> const TVec3<R> TVec3<R>::RightVector = TVec3<R>(0, 1, 0);
using FVector = TVec3<double>;
using FVector3f = TVec3<float>;
struct FIntPoint
{
	int32 X, Y;
	FIntPoint() : X(0), Y(0) {}
	FIntPoint(int32 A, int32 B) : X(A), Y(B) {}
	bool operator==(const FIntPoint& O) const { return X == O.X && Y == O.Y; }
	bool operator!=(const FIntPoint& O) const { return !(*this == O); }
	bool operator<(const FIntPoint& O) const { return X != O.X ? X < O.X : Y < O.Y; }
	static const FIntPoint ZeroValue;
};
struct FIntRect
{
	FIntPoint Min, Max;
	FIntRect() {}
	FIntRect(FIntPoint A, FIntPoint B) : Min(A), Max(B) {}
	FIntRect(int32 a, int32 b, int32 c, int32 d) : Min(a, b), Max(c, d) {}
};
inline const FIntPoint FIntPoint::ZeroValue;

struct FIntRect
{
	FIntPoint Min, Max;
	FIntRect() = default;
	FIntRect(FIntPoint A, FIntPoint B) : Min(A), Max(B) {}
	FIntRect(int32 X0, int32 Y0, int32 X1, int32 Y1) : Min(X0, Y0), Max(X1, Y1) {}
};
struct FBox2D
{
	FVector2D Min, Max;
	bool bIsValid;
	FBox2D() : bIsValid(false) {}
	FBox2D(EForceInit) : Min(0, 0), Max(0, 0), bIsValid(false) {}
	FBox2D(const FVector2D& A, const FVector2D& B) : Min(A), Max(B), bIsValid(true) {}
	FBox2D& operator+=(const FVector2D& P)
	{
		if (bIsValid)
		{
			Min.X = std::min(Min.X, P.X);
			Min.Y = std::min(Min.Y, P.Y);
			Max.X = std::max(Max.X, P.X);
			Max.Y = std::max(Max.Y, P.Y);
		}
		else
		{
			Min = Max = P;
			bIsValid = true;
		}
		return *this;
	}
	FBox2D& operator+=(const FBox2D& B)
	{
		if (B.bIsValid)
		{
			*this += B.Min;
			*this += B.Max;
		}
		return *this;
	}
	bool IsInside(const FVector2D& P) const { return P.X > Min.X && P.X < Max.X && P.Y > Min.Y && P.Y < Max.Y; }
	FVector2D GetSize() const { return Max - Min; }
	FVector2D GetCenter() const { return (Min + Max) * 0.5; }
	FBox2D ExpandBy(double W) const { return FBox2D(Min - FVector2D(W, W), Max + FVector2D(W, W)); }
	bool Intersect(const FBox2D& O) const { return !(Min.X > O.Max.X || O.Min.X > Max.X || Min.Y > O.Max.Y || O.Min.Y > Max.Y); }
};

inline uint32 GetTypeHash(const FIntPoint& P) { return (uint32)P.X * 73856093u ^ (uint32)P.Y * 19349663u; }
inline uint32 GetTypeHash(int32 V) { return (uint32)V; }
inline uint32 GetTypeHash(uint32 V) { return V; }
inline uint32 GetTypeHash(bool V) { return V; }
inline uint32 GetTypeHash(double V)
{
	uint64 U;
	memcpy(&U, &V, 8);
	return (uint32)(U ^ (U >> 32));
}
inline uint32 GetTypeHash(const FVector2D& P) { return GetTypeHash(P.X) * 31u + GetTypeHash(P.Y); }
inline uint32 HashCombineFast(uint32 A, uint32 B) { return B + 0x9e3779b9u + (A << 6) + (A >> 2) + A * 31u; }
inline uint32 HashCombine(uint32 A, uint32 B) { return HashCombineFast(A, B); }
struct FMath
{
	template <class T> static T Max(T A, T B) { return A >= B ? A : B; }
	template <class T> static T Min(T A, T B) { return A <= B ? A : B; }
	static double Max(double A, float B) { return Max<double>(A, B); }
	static double Max(float A, double B) { return Max<double>(A, B); }
	static double Min(double A, float B) { return Min<double>(A, B); }
	static double Min(float A, double B) { return Min<double>(A, B); }
	template <class T> static T Max3(T A, T B, T C) { return Max(Max(A, B), C); }
	template <class T> static T Min3(T A, T B, T C) { return Min(Min(A, B), C); }
	template <class T> static T Clamp(T V, T A, T B) { return Max(Min(V, B), A); }
	static double Clamp(double V, double A, double B) { return Max<double>(Min<double>(V, B), A); }
	template <class T> static T Abs(T V) { return V < 0 ? -V : V; }
	template <class T> static T Square(T V) { return V * V; }
	template <class T> static T Cube(T V) { return V * V * V; }
	template <class T, class U> static auto Lerp(const T& A, const T& B, const U& F) { return (T)(A + (B - A) * F); }
	template <class T> static T Sqrt(T V) { return std::sqrt(V); }
	template <class T> static T Sin(T V) { return std::sin(V); }
	template <class T> static T Cos(T V) { return std::cos(V); }
	template <class T> static T Atan(T V) { return std::atan(V); }
	template <class T> static T Log2(T V) { return std::log2(V); }
	template <class T> static T Exp(T V) { return std::exp(V); }
	template <class T> static T Tan(T V) { return std::tan(V); }
	template <class T> static T Asin(T V) { return std::asin(V); }
	template <class T> static T Acos(T V) { return std::acos(V); }
	template <class T> static T Loge(T V) { return std::log(V); }
	template <class T, class U> static auto Atan2(T A, U B) { return std::atan2(A, B); }
	template <class T, class U> static auto Pow(T A, U B) { return std::pow(A, (T)B); }
	template <class T, class U> static auto Fmod(T A, U B) { return std::fmod(A, B); }
	static int32 FloorToInt(double V) { return (int32)std::floor(V); }
	static int32 FloorToInt32(double V) { return (int32)std::floor(V); }
	static int64 FloorToInt64(double V) { return (int64)std::floor(V); }
	static int32 CeilToInt(double V) { return (int32)std::ceil(V); }
	static int32 CeilToInt32(double V) { return (int32)std::ceil(V); }
	static int32 RoundToInt(double V) { return (int32)std::floor(V + 0.5); }
	static int32 RoundToInt32(double V) { return (int32)std::floor(V + 0.5); }
	static int32 TruncToInt(double V) { return (int32)V; }
	static int32 TruncToInt32(double V) { return (int32)V; }
	static float FloorToFloat(float V) { return std::floor(V); }
	static float RoundToFloat(float V) { return std::floor(V + 0.5f); }
	static double FloorToDouble(double V) { return std::floor(V); }
	static double CeilToDouble(double V) { return std::ceil(V); }
	static double RoundToDouble(double V) { return std::floor(V + 0.5); }
	static float Frac(float V) { return V - std::floor(V); }
	static double Frac(double V) { return V - std::floor(V); }
	static float Fractional(float V) { return V - std::trunc(V); }
	template <class T> static T Sign(T V) { return V > 0 ? T(1) : V < 0 ? T(-1) : T(0); }
	template <class T> static T SmoothStep(T A, T B, T X)
	{
		if (X < A) return 0;
		if (X >= B) return 1;
		const T F = (X - A) / (B - A);
		return F * F * (T(3) - T(2) * F);
	}
	static float SmoothStep(float A, float B, double X) { return (float)SmoothStep<double>(A, B, X); }
	static double SmoothStep(double A, double B, float X) { return SmoothStep<double>(A, B, X); }
	template <class T> static T DegreesToRadians(T V) { return V * T(UE_PI / 180.0); }
	template <class T> static T RadiansToDegrees(T V) { return V * T(180.0 / UE_PI); }
	static float FindDeltaAngleDegrees(float A, float B)
	{
		float D = B - A;
		while (D > 180) D -= 360;
		while (D < -180) D += 360;
		return D;
	}
	template <class T> static bool IsNearlyZero(T V, T E = T(1e-4)) { return Abs(V) <= E; }
	template <class T> static bool IsNearlyEqual(T A, T B, T E = T(1e-4)) { return Abs(A - B) <= E; }
	static bool IsFinite(double V) { return std::isfinite(V); }
	static FVector ClosestPointOnSegment(const FVector& P, const FVector& A, const FVector& B)
	{
		const FVector D = B - A;
		const double L = D | D;
		const double T = L > 0 ? Clamp(((P - A) | D) / L, 0.0, 1.0) : 0.0;
		return A + D * T;
	}
	static double LogX(double B, double V) { return ::log(V) / ::log(B); }
	template <class V> static double PointDistToSegmentSquared(const V& P, const V& A, const V& B)
	{
		const double D = PointDistToSegment(P, A, B);
		return D * D;
	}
	static double PointDistToSegment(const FVector& P, const FVector& A, const FVector& B) { return FVector::Dist(P, ClosestPointOnSegment(P, A, B)); }
	static void SegmentDistToSegmentSafe(const FVector& A1, const FVector& B1, const FVector& A2, const FVector& B2, FVector& O1, FVector& O2)
	{
		double Best = 1e300;
		for (int32 K = 0; K <= 200; ++K)
		{
			const FVector P = A2 + (B2 - A2) * (K / 200.0), Q = ClosestPointOnSegment(P, A1, B1);
			const double D = FVector::Dist(P, Q);
			if (D < Best)
			{
				Best = D;
				O1 = Q;
				O2 = P;
			}
		}
	}
	static float PerlinNoise1D(float X);
	static float PerlinNoise2D(const FVector2D& P);
	static float PerlinNoise3D(const FVector& P);
};
struct FLinearColor;
struct FColor
{
	uint8 B, G, R, A;
	FString ToHex() const
	{
		char T[16];
		snprintf(T, 16, "%02X%02X%02X%02X", R, G, B, A);
		return FString(T);
	}
	FColor() {}
	FColor(EForceInit) : B(0), G(0), R(0), A(0) {}
	constexpr FColor(uint8 r, uint8 g, uint8 b, uint8 a = 255) : B(b), G(g), R(r), A(a) {}
	static FColor FromHex(const FString& H)
	{
		std::string S = H.S;
		if (!S.empty() && S[0] == '#') S = S.substr(1);
		unsigned V = (unsigned)strtoul(S.c_str(), nullptr, 16);
		return S.size() == 8 ? FColor(V >> 24, V >> 16, V >> 8, V) : FColor(V >> 16, V >> 8, V);
	}
	bool operator==(const FColor& O) const { return R == O.R && G == O.G && B == O.B && A == O.A; }
	bool operator!=(const FColor& O) const { return !(*this == O); }
	static const FColor White, Black;
};
struct FLinearColor
{
	float R, G, B, A;
	FLinearColor() {}
	FLinearColor(EForceInit) : R(0), G(0), B(0), A(0) {}
	constexpr FLinearColor(float r, float g, float b, float a = 1.0f) : R(r), G(g), B(b), A(a) {}
	FLinearColor(const FColor& C);
	FLinearColor operator+(const FLinearColor& O) const { return {R + O.R, G + O.G, B + O.B, A + O.A}; }
	FLinearColor operator-(const FLinearColor& O) const { return {R - O.R, G - O.G, B - O.B, A - O.A}; }
	FLinearColor operator*(float S) const { return {R * S, G * S, B * S, A * S}; }
	FLinearColor operator*(const FLinearColor& O) const { return {R * O.R, G * O.G, B * O.B, A * O.A}; }
	bool Equals(const FLinearColor& O, float E = 1e-4f) const
	{
		return std::fabs(R - O.R) <= E && std::fabs(G - O.G) <= E && std::fabs(B - O.B) <= E && std::fabs(A - O.A) <= E;
	}
	bool operator==(const FLinearColor& O) const { return R == O.R && G == O.G && B == O.B && A == O.A; }
	FLinearColor& operator*=(float S)
	{
		R *= S;
		G *= S;
		B *= S;
		A *= S;
		return *this;
	}
	FLinearColor& operator+=(const FLinearColor& O)
	{
		R += O.R;
		G += O.G;
		B += O.B;
		A += O.A;
		return *this;
	}
	FColor ToFColor(bool bSRGB) const;
	FColor ToFColorSRGB() const { return ToFColor(true); }
	FLinearColor GetClamped(float A0 = 0.0f, float B0 = 1.0f) const { return {std::clamp(R, A0, B0), std::clamp(G, A0, B0), std::clamp(B, A0, B0), std::clamp(A, A0, B0)}; }
	float GetLuminance() const { return R * 0.3f + G * 0.59f + B * 0.11f; }
	static FLinearColor LerpUsing(const FLinearColor& A, const FLinearColor& B, float F) { return A + (B - A) * F; }
	FLinearColor LinearRGBToHSV() const
	{
		const float Mn = std::min(std::min(R, G), B), Mx = std::max(std::max(R, G), B), D = Mx - Mn;
		const float H = Mx == Mn  ? 0.0f
						: Mx == R ? fmodf((G - B) / D * 60.0f + 360.0f, 360.0f)
						: Mx == G ? (B - R) / D * 60.0f + 120.0f
								  : (R - G) / D * 60.0f + 240.0f;
		return {H, Mx == 0 ? 0 : D / Mx, Mx, A};
	}
	FLinearColor HSVToLinearRGB() const
	{
		const float H6 = R / 60.0f, Fl = floorf(H6), F = H6 - Fl;
		const float V[4] = {B, B * (1 - G), B * (1 - F * G), B * (1 - (1 - F) * G)};
		static const uint32 S[6][3] = {{0, 3, 1}, {2, 0, 1}, {1, 0, 3}, {1, 2, 0}, {3, 1, 0}, {0, 1, 2}};
		const uint32 I = ((uint32)Fl) % 6;
		return {V[S[I][0]], V[S[I][1]], V[S[I][2]], A};
	}
	static const FLinearColor White, Black, Transparent, Red, Gray;
};
struct FRandomStream
{
	int32 Seed;
	explicit FRandomStream(int32 S = 0) : Seed(S) {}
	void Next() { Seed = (int32)((uint32)Seed * 196314165u + 907633515u); }
	float GetFraction()
	{
		Next();
		uint32 V = 0x3F800000u | ((uint32)Seed >> 9);
		float F;
		memcpy(&F, &V, 4);
		return F - 1.0f;
	}
	float FRand() { return GetFraction(); }
	float FRandRange(float A, float B) { return A + (B - A) * GetFraction(); }
	int32 RandHelper(int32 N) { return N > 0 ? FMath::Min((int32)(GetFraction() * N), N - 1) : 0; }
	int32 RandRange(int32 A, int32 B) { return A + RandHelper(B - A + 1); }
};
struct FMemory
{
	static void* Memcpy(void* A, const void* B, size_t N) { return memcpy(A, B, N); }
	static int Memcmp(const void* A, const void* B, size_t N) { return memcmp(A, B, N); }
	static void* Malloc(size_t N) { return malloc(N); }
	static void Free(void* P) { free(P); }
	static void Memzero(void* P, size_t N) { memset(P, 0, N); }
};
struct FCString
{
	static int Stricmp(const char* A, const char* B) { return strcasecmp(A, B); }
	static float Atof(const char* C) { return (float)atof(C); }
	static double Atod(const char* C) { return atof(C); }
	static int32 Atoi(const char* C) { return atoi(C); }
};
struct FPlatformTime
{
	static double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
};
extern std::string GCommandLine, GContentDir, GProjectDir;
struct FCommandLine
{
	static const char* Get() { return GCommandLine.c_str(); }
};
struct FParse
{
	static bool Param(const char* L, const char* W)
	{
		std::string S = std::string(" ") + L + " ", M = std::string(" -") + W + " ";
		return S.find(M) != std::string::npos;
	}
	static bool Value(const char* L, const char* M, FString& Out, bool = true)
	{
		std::string S(L), K = std::string("-") + M;
		auto A = S.find(K);
		if (A == std::string::npos) return false;
		A += K.size();
		auto B = S.find(' ', A);
		Out.S = S.substr(A, B == std::string::npos ? B : B - A);
		return true;
	}
	static bool Value(const char* L, const char* M, float& Out)
	{
		FString T;
		if (!Value(L, M, T)) return false;
		Out = (float)atof(*T);
		return true;
	}
	static bool Value(const char* L, const char* M, double& Out)
	{
		FString T;
		if (!Value(L, M, T)) return false;
		Out = atof(*T);
		return true;
	}
	static bool Value(const char* L, const char* M, int32& Out)
	{
		FString T;
		if (!Value(L, M, T)) return false;
		Out = atoi(*T);
		return true;
	}
};
struct FPaths
{
	static FString ProjectContentDir() { return GContentDir; }
	static FString ProjectDir() { return GProjectDir; }
	static FString ProjectSavedDir() { return FString("/tmp/no-saved"); }
	static bool FileExists(const FString& P) { return std::ifstream(P.S).good(); }
	static FString ConvertRelativePathToFull(const FString& P) { return P; }
	static FString GetPath(const FString& P) { return P.S.substr(0, P.S.rfind('/')); }
	static FString GetCleanFilename(const FString& P) { return P.S.substr(P.S.rfind('/') + 1); }
	template <class... X> static FString Combine(const FString& A, X&&... V)
	{
		std::string O = A.S;
		for (const FString& P : {FString(V)...})
		{
			if (!O.empty() && O.back() != '/') O += '/';
			O += P.S;
		}
		return O;
	}
};
struct FFileHelper
{
	enum class EEncodingOptions
	{
		ForceUTF8WithoutBOM
	};
	static bool LoadFileToString(FString& Out, const char* P)
	{
		std::ifstream F(P, std::ios::binary);
		if (!F) return false;
		std::stringstream B;
		B << F.rdbuf();
		Out.S = B.str();
		return true;
	}
	static bool LoadFileToArray(TArray<uint8>& Out, const char* P, uint32 = 0)
	{
		std::ifstream F(P, std::ios::binary);
		if (!F) return false;
		Out.D.assign(std::istreambuf_iterator<char>(F), {});
		return true;
	}
	static bool SaveStringToFile(const FString&, const char*, EEncodingOptions = {}) { return false; }
};
enum
{
	FILEREAD_Silent = 1
};
struct IFileManager
{
	void FindFiles(TArray<FString>&, const char*, bool, bool) {}
	void FindFiles(TArray<FString>&, const char*, const char* = nullptr) {}
	static IFileManager& Get()
	{
		static IFileManager M;
		return M;
	}
	bool FileExists(const char* P) { return FPaths::FileExists(P); }
};
enum class EParallelForFlags
{
	None,
	BackgroundPriority
};
template <class F> void ParallelFor(int32 N, F&& Fn, ...)
{
	const int32 T = std::min(4, std::max(1, N));
	std::atomic<int32> At{0};
	std::vector<std::thread> W;
	for (int32 K = 0; K < T; ++K)
		W.emplace_back(
			[&]
			{
				for (;;)
				{
					int32 I = At++;
					if (I >= N) return;
					Fn(I);
				}
			});
	for (auto& X : W) X.join();
}

// FIELD EXTRAS
#include <future>
#define UE_DOUBLE_TWO_PI 6.283185307179586476925286766559
#define UE_DOUBLE_SMALL_NUMBER 1.e-8
#define MAX_uint32 0xffffffffu
#define ECVF_Default 0
#define TCHAR_TO_UTF8(X) (X)
typedef char ANSICHAR;
typedef size_t SIZE_T;
struct FCStringAnsi
{
	static int Strlen(const char* X) { return (int)strlen(X); }
	static double Atod(const char* X) { return atof(X); }
};
#include <mutex>
struct FCriticalSection
{
	std::recursive_mutex M;
	void Lock() { M.lock(); }
	void Unlock() { M.unlock(); }
};
struct FScopeLock
{
	FCriticalSection* G;
	FScopeLock(FCriticalSection* g) : G(g) { G->Lock(); }
	~FScopeLock() { G->Unlock(); }
};
#define UTF8_TO_TCHAR(X) (X)
struct FIntVector
{
	int32 X = 0, Y = 0, Z = 0;
	FIntVector() {}
	FIntVector(int32 A, int32 B, int32 C) : X(A), Y(B), Z(C) {}
	bool operator==(const FIntVector& O) const { return X == O.X && Y == O.Y && Z == O.Z; }
	bool operator<(const FIntVector& O) const { return X != O.X ? X < O.X : Y != O.Y ? Y < O.Y : Z < O.Z; }
};
inline uint32 GetTypeHash(const FIntVector& P) { return (uint32)P.X * 73856093u ^ (uint32)P.Y * 19349663u ^ (uint32)P.Z * 83492791u; }
inline FIntVector& operator+=(FIntVector& A, const FIntVector& B)
{
	A.X += B.X;
	A.Y += B.Y;
	A.Z += B.Z;
	return A;
}
struct FIntVector4
{
	int32 X = 0, Y = 0, Z = 0, W = 0;
	FIntVector4() {}
	FIntVector4(int32 A, int32 B, int32 C, int32 E) : X(A), Y(B), Z(C), W(E) {}
	bool operator==(const FIntVector4&) const = default;
};
namespace Algo
{
template <class T> void Reverse(T& List) { std::reverse(List.D.begin(), List.D.end()); }
} // namespace Algo
struct FCrc
{
	static uint32 MemCrc32(const void* A, int64 N, uint32 C = 0)
	{
		const uint8* B = (const uint8*)A;
		uint32 H = C ^ 2166136261u;
		for (int64 I = 0; I < N; ++I) H = (H ^ B[I]) * 16777619u;
		return H;
	}
	static uint32 StrCrc32(const char* A, uint32 C = 0) { return MemCrc32(A, (int64)strlen(A), C); }
};
template <class T> struct TFuture
{
	std::shared_ptr<std::future<T>> F;
	bool IsValid() const { return F && F->valid(); }
	bool IsReady() const { return !IsValid() || F->wait_for(std::chrono::seconds(0)) == std::future_status::ready; }
	void Wait() const
	{
		if (IsValid()) F->wait();
	}
	T Get() const { return F->get(); }
};
template <class T> struct TPromise
{
	std::promise<T> P;
	TFuture<T> GetFuture()
	{
		TFuture<T> O;
		O.F = std::make_shared<std::future<T>>(P.get_future());
		return O;
	}
	void SetValue() { P.set_value(); }
};
enum class EAsyncExecution
{
	Thread,
	ThreadPool,
	TaskGraph,
	LargeThreadPool
};
template <class F> auto Async(EAsyncExecution, F&& Fn)
{
	using T = decltype(Fn());
	TFuture<T> O;
	O.F = std::make_shared<std::future<T>>(std::async(std::launch::async, std::forward<F>(Fn)));
	return O;
}
inline FString& operator_dummy(FString& S) { return S; }
inline FString operator+(const FString& A, const char* B) { return FString(A.S + B); }
inline uint32 GetTypeHash(const FString& S)
{
	uint32 H = 2166136261u;
	for (char C : S.S) H = (H ^ (uint8)tolower(C)) * 16777619u;
	return H;
}

// FIELD EXTRAS 2
#define UE_DOUBLE_HALF_PI 1.5707963267948966
#define UE_HALF_PI 1.5707963f
struct FRotator
{
	double Pitch = 0, Yaw = 0, Roll = 0;
	FRotator() {}
	FRotator(double P, double Y, double R) : Pitch(P), Yaw(Y), Roll(R) {}
	static const FRotator ZeroRotator;
	static double ClampAxis(double A)
	{
		A = std::fmod(A, 360.0);
		return A < 0 ? A + 360.0 : A;
	}
	static double NormalizeAxis(double A)
	{
		A = ClampAxis(A);
		return A > 180.0 ? A - 360.0 : A;
	}
	inline FVector RotateVector(const FVector& V) const;
	inline FVector Vector() const { return RotateVector(FVector(1, 0, 0)); }
	inline struct FQuat Quaternion() const;
};
inline const FRotator FRotator::ZeroRotator;
struct FMatrix
{
	FVector A, B, C, T;
	FMatrix(const FVector& X, const FVector& Y, const FVector& Z, const FVector& W) : A(X), B(Y), C(Z), T(W) {}
	struct FQuat ToQuat() const;
};
struct FQuat
{
	double X = 0, Y = 0, Z = 0, W = 1;
	FQuat() {}
	FQuat(double A, double B, double C, double D) : X(A), Y(B), Z(C), W(D) {}
	FQuat(const FVector& A, double R)
	{
		const double S = std::sin(R * 0.5);
		X = A.X * S;
		Y = A.Y * S;
		Z = A.Z * S;
		W = std::cos(R * 0.5);
	}
	FVector RotateVector(const FVector& V) const
	{
		const FVector Q(X, Y, Z), T = FVector::CrossProduct(Q, V) * 2.0;
		return V + T * W + FVector::CrossProduct(Q, T);
	}
	FVector UnrotateVector(const FVector& V) const { return FQuat(-X, -Y, -Z, W).RotateVector(V); }
	FVector operator*(const FVector& V) const { return RotateVector(V); }
	FQuat operator*(const FQuat& Q) const
	{
		return FQuat(W * Q.X + X * Q.W + Y * Q.Z - Z * Q.Y, W * Q.Y - X * Q.Z + Y * Q.W + Z * Q.X, W * Q.Z + X * Q.Y - Y * Q.X + Z * Q.W,
					 W * Q.W - X * Q.X - Y * Q.Y - Z * Q.Z);
	}
	static const FQuat Identity;
	static FQuat FindBetweenNormals(const FVector& A, const FVector& B)
	{
		const FVector C = FVector::CrossProduct(A, B);
		FQuat Q(C.X, C.Y, C.Z, 1.0 + FVector::DotProduct(A, B));
		const double L = std::sqrt(Q.X * Q.X + Q.Y * Q.Y + Q.Z * Q.Z + Q.W * Q.W);
		return L < 1e-9 ? FQuat(1, 0, 0, 0) : FQuat(Q.X / L, Q.Y / L, Q.Z / L, Q.W / L);
	}
	explicit FQuat(const FRotator& R)
	{
		const double H = UE_DOUBLE_PI / 360.0, SP = std::sin(R.Pitch * H), CP = std::cos(R.Pitch * H), SY = std::sin(R.Yaw * H), CY = std::cos(R.Yaw * H),
					 SR = std::sin(R.Roll * H), CR = std::cos(R.Roll * H);
		X = CR * SP * SY - SR * CP * CY;
		Y = -CR * SP * CY - SR * CP * SY;
		Z = CR * CP * SY - SR * SP * CY;
		W = CR * CP * CY + SR * SP * SY;
	}
};
inline const FQuat FQuat::Identity;
namespace EAxis
{
enum Type
{
	None,
	X,
	Y,
	Z
};
}
struct FRotationMatrix
{
	FRotator Turn;
	explicit FRotationMatrix(const FRotator& R) : Turn(R) {}
	FVector GetUnitAxis(EAxis::Type A) const { return Turn.RotateVector(A == EAxis::X ? FVector(1, 0, 0) : A == EAxis::Y ? FVector(0, 1, 0) : FVector(0, 0, 1)); }
	/** (The first axis kept as it is given, the third as near to it as may be.) */
	static FMatrix MakeFromXZ(const FVector& X, const FVector& Z)
	{
		const FVector NewX = X.GetSafeNormal(), NewY = FVector::CrossProduct(Z.GetSafeNormal(), NewX).GetSafeNormal();
		return FMatrix(NewX, NewY, FVector::CrossProduct(NewX, NewY), FVector(0, 0, 0));
	}
};
inline FQuat FRotator::Quaternion() const { return FQuat(*this); }
inline FVector FRotator::RotateVector(const FVector& V) const { return FQuat(*this).RotateVector(V); }
inline FQuat FMatrix::ToQuat() const
{
	const double M00 = A.X, M11 = B.Y, M22 = C.Z, Tr = M00 + M11 + M22;
	FQuat Q;
	if (Tr > 0)
	{
		const double S = std::sqrt(Tr + 1.0) * 2;
		Q.W = 0.25 * S;
		Q.X = (B.Z - C.Y) / S;
		Q.Y = (C.X - A.Z) / S;
		Q.Z = (A.Y - B.X) / S;
	}
	else if (M00 > M11 && M00 > M22)
	{
		const double S = std::sqrt(1.0 + M00 - M11 - M22) * 2;
		Q.W = (B.Z - C.Y) / S;
		Q.X = 0.25 * S;
		Q.Y = (B.X + A.Y) / S;
		Q.Z = (C.X + A.Z) / S;
	}
	else if (M11 > M22)
	{
		const double S = std::sqrt(1.0 + M11 - M00 - M22) * 2;
		Q.W = (C.X - A.Z) / S;
		Q.X = (B.X + A.Y) / S;
		Q.Y = 0.25 * S;
		Q.Z = (C.Y + B.Z) / S;
	}
	else
	{
		const double S = std::sqrt(1.0 + M22 - M00 - M11) * 2;
		Q.W = (A.Y - B.X) / S;
		Q.X = (C.X + A.Z) / S;
		Q.Y = (C.Y + B.Z) / S;
		Q.Z = 0.25 * S;
	}
	return Q;
}
struct FBox
{
	FVector Min, Max;
	bool IsValid = false;
	FBox() {}
	FBox(EForceInit) : Min(0, 0, 0), Max(0, 0, 0) {}
	FBox(const FVector& A, const FVector& B) : Min(A), Max(B), IsValid(true) {}
	FBox& operator+=(const FVector& P)
	{
		if (!IsValid)
		{
			Min = Max = P;
			IsValid = true;
		}
		else
			for (int32 K = 0; K < 3; ++K)
			{
				Min[K] = std::min(Min[K], P[K]);
				Max[K] = std::max(Max[K], P[K]);
			}
		return *this;
	}
	explicit FBox(const TArray<FVector>& A)
	{
		for (const FVector& P : A) *this += P;
	}
	FVector GetSize() const { return Max - Min; }
	FVector GetCenter() const { return (Min + Max) * 0.5; }
	FVector GetExtent() const { return (Max - Min) * 0.5; }
};
template <class T> struct TGuardValue
{
	T& R;
	T O;
	template <class U> TGuardValue(T& A, const U& V) : R(A), O(A) { A = V; }
	~TGuardValue() { R = O; }
};
template <class T> struct TGuardValue<const T&>
{
	TGuardValue(...) {}
};
enum EThreadPriority
{
	TPri_Normal,
	TPri_BelowNormal,
	TPri_Lowest
};
struct FPlatformMisc
{
	static int32 NumberOfCores() { return 4; }
	static int32 NumberOfCoresIncludingHyperthreads() { return 4; }
	static int32 NumberOfWorkerThreadsToSpawn() { return 4; }
};
/** (std::async's own future waits for its thread as it goes: whoever drops it would stand still, as no one does in the engine. All are kept.) */
inline std::vector<std::shared_ptr<void>>& ThreadsBegun()
{
	static std::vector<std::shared_ptr<void>> All;
	return All;
}
template <class F> auto AsyncThread(F&& Fn, uint32 = 0, EThreadPriority = TPri_Normal)
{
	auto Begun = Async(EAsyncExecution::Thread, std::forward<F>(Fn));
	ThreadsBegun().push_back(Begun.F);
	return Begun;
}

// FIELD EXTRAS 3
template <class F> struct TOnExit
{
	F Fn;
	~TOnExit() { Fn(); }
};
struct FOnExitMaker
{
	template <class F> TOnExit<F> operator+(F&& Fn) { return TOnExit<F>{std::forward<F>(Fn)}; }
};
#define OE_CAT2(A, B) A##B
#define OE_CAT(A, B) OE_CAT2(A, B)
#define ON_SCOPE_EXIT const auto OE_CAT(OnExit_, __LINE__) = FOnExitMaker() + [&]()
template <class T> using TUniqueFunction = std::function<T>;
