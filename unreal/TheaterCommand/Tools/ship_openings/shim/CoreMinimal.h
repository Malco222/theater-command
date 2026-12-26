#pragma once

// A small stand-in for the few pieces of Unreal's core that the ships' looks (Battle/ShipLooks.cpp) are written with, so that
// the game's own file can be compiled and run in the cloud, where there is no Unreal (Tools/ship_openings/run.sh). It copies
// no engine code; only the names and the meaning of what that file calls. Not for the game: nothing under Source/ may
// include it.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using int32 = std::int32_t;
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
using uint8 = std::uint8_t;
using TCHAR = char;

#define TEXT(X) X
#define UTF8_TO_TCHAR(X) (X)
#define TCHAR_TO_UTF8(X) (X)
#define INDEX_NONE (-1)
#define UE_LOG(Category, Verbosity, Format, ...) ShimLog(#Verbosity, Format, ##__VA_ARGS__)

inline int ShimWarned = 0;
template <class... A> void ShimLog(const char* How, const char* Format, A... Args)
{
	if (std::string(How) == "Warning")
	{
		++ShimWarned;
		if constexpr (sizeof...(Args) > 0) { std::printf(Format, Args...); } else { std::printf("%s", Format); }
		std::printf("\n");
	}
}

enum class EAllowShrinking { No, Yes };
template <class T> std::remove_reference_t<T>&& MoveTemp(T&& Of) { return static_cast<std::remove_reference_t<T>&&>(Of); }
template <class T> using TFunctionRef = std::function<T>;

template <class T> struct TUniquePtr : std::unique_ptr<T>
{
	using std::unique_ptr<T>::unique_ptr;
	TUniquePtr(std::unique_ptr<T>&& Of) : std::unique_ptr<T>(std::move(Of)) {}
	bool IsValid() const { return this->get() != nullptr; }
	void Reset() { this->reset(); }
};
template <class T, class... A> TUniquePtr<T> MakeUnique(A&&... Args) { return TUniquePtr<T>(std::make_unique<T>(std::forward<A>(Args)...)); }

template <class T> struct TArray : std::vector<T>
{
	using std::vector<T>::vector;
	int32 Num() const { return static_cast<int32>(this->size()); }
	int32 Add(const T& One) { this->push_back(One); return Num() - 1; }
	int32 AddUnique(const T& One) { const auto Is = std::find(this->begin(), this->end(), One); return Is == this->end() ? Add(One) : static_cast<int32>(Is - this->begin()); }
	T& AddDefaulted_GetRef() { this->emplace_back(); return this->back(); }
	void Reset() { this->clear(); }
	void RemoveAt(int32 At, int32 Count = 1, EAllowShrinking = EAllowShrinking::Yes) { this->erase(this->begin() + At, this->begin() + At + Count); }
	void RemoveAtSwap(int32 At, int32 = 1, EAllowShrinking = EAllowShrinking::Yes) { (*this)[At] = this->back(); this->pop_back(); }
	void RemoveSingle(const T& One) { const auto Is = std::find(this->begin(), this->end(), One); if (Is != this->end()) { this->erase(Is); } }
	template <class F> int32 RemoveAll(F Is) { return static_cast<int32>(std::erase_if(static_cast<std::vector<T>&>(*this), Is)); }
	template <class F> bool ContainsByPredicate(F Is) const { return std::any_of(this->begin(), this->end(), Is); }
	T& operator[](int32 At) { return this->at(static_cast<size_t>(At)); }
	const T& operator[](int32 At) const { return this->at(static_cast<size_t>(At)); }
};

template <class K, class V> struct TPair
{
	K Key;
	V Value;
};
template <class K, class V> struct TMap : std::vector<TPair<K, V>>
{
	V* Find(const K& Key) { for (TPair<K, V>& One : *this) { if (One.Key == Key) { return &One.Value; } } return nullptr; }
	const V* Find(const K& Key) const { return const_cast<TMap*>(this)->Find(Key); }
	V& FindOrAdd(const K& Key) { if (V* Is = Find(Key)) { return *Is; } this->push_back({ Key, V() }); return this->back().Value; }
	V& Add(const K& Key, const V& Value) { return FindOrAdd(Key) = Value; }
	bool Contains(const K& Key) const { return Find(Key) != nullptr; }
	int32 Remove(const K& Key) { return static_cast<int32>(std::erase_if(static_cast<std::vector<TPair<K, V>>&>(*this), [&Key](const TPair<K, V>& One) { return One.Key == Key; })); }
	void Reset() { this->clear(); }
};

struct FString
{
	std::string S;
	FString() = default;
	FString(const char* Of) : S(Of) {}
	FString(const std::string& Of) : S(Of) {}
	const char* operator*() const { return S.c_str(); }
	bool IsEmpty() const { return S.empty(); }
	bool StartsWith(const FString& W) const { return S.rfind(W.S, 0) == 0; }
	FString RightChop(int32 N) const { return FString(S.substr(std::min(S.size(), static_cast<size_t>(N)))); }
	bool Split(const char* On, FString* Left, FString* Right) const
	{
		const size_t K = S.find(On);
		if (K == std::string::npos) { return false; }
		*Left = FString(S.substr(0, K));
		*Right = FString(S.substr(K + std::string(On).size()));
		return true;
	}
	friend bool operator==(const FString& A, const FString& B) { return A.S == B.S; }
	friend FString operator+(const FString& A, const FString& B) { return FString(A.S + B.S); }
	friend FString operator/(const FString& A, const FString& B) { return FString(A.S + "/" + B.S); }
};
struct FCString { static float Atof(const char* W) { return std::strtof(W, nullptr); } };

struct FMath
{
	template <class T> static T Max(T A, T B) { return A < B ? B : A; }
	template <class T> static T Min(T A, T B) { return B < A ? B : A; }
	template <class T> static T Clamp(T X, T Least, T Most) { return X < Least ? Least : X > Most ? Most : X; }
	template <class T> static T Abs(T X) { return X < T(0) ? -X : X; }
	template <class T> static T Square(T X) { return X * X; }
};

struct FVector
{
	double X = 0.0, Y = 0.0, Z = 0.0;
	static const FVector ZeroVector, UpVector, ForwardVector, RightVector;
	FVector() = default;
	FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
	FVector operator+(const FVector& O) const { return { X + O.X, Y + O.Y, Z + O.Z }; }
	FVector operator-(const FVector& O) const { return { X - O.X, Y - O.Y, Z - O.Z }; }
	FVector operator-() const { return { -X, -Y, -Z }; }
	FVector operator*(double K) const { return { X * K, Y * K, Z * K }; }
	FVector operator/(double K) const { return { X / K, Y / K, Z / K }; }
	FVector& operator+=(const FVector& O) { return *this = *this + O; }
	double SizeSquared() const { return X * X + Y * Y + Z * Z; }
	FVector GetSafeNormal() const { const double L = std::sqrt(SizeSquared()); return L > 1.0e-8 ? *this / L : FVector(); }
	static double Dist(const FVector& A, const FVector& B) { return std::sqrt((A - B).SizeSquared()); }
	static double Dot(const FVector& A, const FVector& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	static FVector Cross(const FVector& A, const FVector& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
};
struct FVector4
{
	double X = 0.0, Y = 0.0, Z = 0.0, W = 1.0;
	FVector4() = default;
	explicit FVector4(double InX, double InY = 0.0, double InZ = 0.0, double InW = 1.0) : X(InX), Y(InY), Z(InZ), W(InW) {}
};
inline const FVector FVector::ZeroVector, FVector::UpVector(0.0, 0.0, 1.0), FVector::ForwardVector(1.0, 0.0, 0.0), FVector::RightVector(0.0, 1.0, 0.0);

struct FQuat
{
	FVector Q;
	double W = 1.0;
	FVector RotateVector(const FVector& V) const { const FVector T = FVector::Cross(Q, V) * 2.0; return V + T * W + FVector::Cross(Q, T); }
};
/** Degrees: Pitch lifts the nose (+X), Yaw turns +X toward +Y, Roll lowers the right hand (+Y). */
struct FRotator
{
	double Pitch = 0.0, Yaw = 0.0, Roll = 0.0;
	FRotator(double InPitch, double InYaw, double InRoll) : Pitch(InPitch), Yaw(InYaw), Roll(InRoll) {}
	FQuat Quaternion() const
	{
		constexpr double Half = 3.14159265358979323846 / 360.0;
		const double Sp = std::sin(Pitch * Half), Cp = std::cos(Pitch * Half), Sy = std::sin(Yaw * Half), Cy = std::cos(Yaw * Half), Sr = std::sin(Roll * Half), Cr = std::cos(Roll * Half);
		return { FVector(Cr * Sp * Sy - Sr * Cp * Cy, -Cr * Sp * Cy - Sr * Cp * Sy, Cr * Cp * Sy - Sr * Sp * Cy), Cr * Cp * Cy + Sr * Sp * Sy };
	}
	FVector RotateVector(const FVector& V) const { return Quaternion().RotateVector(V); }
};
/** (a scene stands where it is made, unturned) */
struct FTransform
{
	FVector At;
	static const FTransform Identity;
	FVector TransformPosition(const FVector& P) const { return P + At; }
	FVector TransformVector(const FVector& V) const { return V; }
	FVector TransformVectorNoScale(const FVector& V) const { return V; }
};
inline const FTransform FTransform::Identity;
