#pragma once

// The engine's stand-ins for Campaign/CampaignShips.cpp, the warships that the game builds in code and shows on the unit cards,
// so that built_ships.cpp makes the very same shapes with no engine: as much of its vectors, colours, lists and words as those
// files touch, written to do what the engine's do.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>

using int32 = std::int32_t;
using uint8 = std::uint8_t;
using TCHAR = char;
#define TEXT(X) X
#define INDEX_NONE (-1)
#define UE_DOUBLE_PI (3.141592653589793)
#define UE_DOUBLE_HALF_PI (1.5707963267948966)
#define UE_DOUBLE_TWO_PI (6.283185307179586)

struct FMath
{
	static double Cos(double X) { return std::cos(X); }
	static double Sin(double X) { return std::sin(X); }
	static double Pow(double X, double Y) { return std::pow(X, Y); }
	static double DegreesToRadians(double X) { return X * (UE_DOUBLE_PI / 180.0); }
	static int32 CeilToInt32(double X) { return static_cast<int32>(std::ceil(X)); }
	template <class T> static T Abs(T X) { return X < T(0) ? -X : X; }
	template <class T> static T Sign(T X) { return X > T(0) ? T(1) : X < T(0) ? T(-1) : T(0); }
	template <class T> static T Square(T X) { return X * X; }
	template <class T> static T Max(T A, T B) { return A >= B ? A : B; }
	template <class T> static T Min(T A, T B) { return A <= B ? A : B; }
	template <class T> static T Min3(T A, T B, T C) { return Min(Min(A, B), C); }
	template <class T> static T Clamp(T X, T Low, T High) { return X < Low ? Low : X > High ? High : X; }
	template <class T, class U> static T Lerp(const T& A, const T& B, U K) { return static_cast<T>(A + (B - A) * K); }
	/** (only a little rust and soot go by it: a smooth wave stands for the engine's noise) */
	static float PerlinNoise1D(float X) { return 0.6f * std::sin(X * 2.1f) * std::sin(X * 0.7f + 1.3f); }
};

struct FVector2D
{
	double X = 0.0, Y = 0.0;
	FVector2D() = default;
	FVector2D(double InX, double InY) : X(InX), Y(InY) {}
	static const FVector2D ZeroVector;
	FVector2D operator+(const FVector2D& V) const { return { X + V.X, Y + V.Y }; }
	FVector2D operator-(const FVector2D& V) const { return { X - V.X, Y - V.Y }; }
	FVector2D operator-() const { return { -X, -Y }; }
	FVector2D operator*(double S) const { return { X * S, Y * S }; }
	FVector2D operator/(double S) const { return { X / S, Y / S }; }
	FVector2D& operator+=(const FVector2D& V) { X += V.X; Y += V.Y; return *this; }
	double operator|(const FVector2D& V) const { return X * V.X + Y * V.Y; }
	double Size() const { return std::hypot(X, Y); }
	FVector2D GetSafeNormal() const { const double L = Size(); return L > 1.0e-8 ? *this / L : FVector2D(); }
};
inline const FVector2D FVector2D::ZeroVector(0.0, 0.0);

struct FVector
{
	double X = 0.0, Y = 0.0, Z = 0.0;
	FVector() = default;
	FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
	static const FVector ZeroVector, UpVector;
	FVector operator+(const FVector& V) const { return { X + V.X, Y + V.Y, Z + V.Z }; }
	FVector operator-(const FVector& V) const { return { X - V.X, Y - V.Y, Z - V.Z }; }
	FVector operator-() const { return { -X, -Y, -Z }; }
	FVector operator*(double S) const { return { X * S, Y * S, Z * S }; }
	FVector operator*(const FVector& V) const { return { X * V.X, Y * V.Y, Z * V.Z }; }
	FVector operator/(double S) const { return { X / S, Y / S, Z / S }; }
	FVector& operator+=(const FVector& V) { return *this = *this + V; }
	double operator|(const FVector& V) const { return X * V.X + Y * V.Y + Z * V.Z; }
	FVector operator^(const FVector& V) const { return { Y * V.Z - Z * V.Y, Z * V.X - X * V.Z, X * V.Y - Y * V.X }; }
	double Size() const { return std::sqrt(*this | *this); }
	FVector GetSafeNormal() const { const double L = Size(); return L > 1.0e-8 ? *this / L : FVector(); }
	bool IsNearlyZero() const { return std::fabs(X) <= 1.0e-4 && std::fabs(Y) <= 1.0e-4 && std::fabs(Z) <= 1.0e-4; }
	void FindBestAxisVectors(FVector& A, FVector& B) const
	{
		const FVector First = std::fabs(Z) > std::fabs(X) && std::fabs(Z) > std::fabs(Y) ? FVector(1.0, 0.0, 0.0) : FVector(0.0, 0.0, 1.0);
		A = (First - *this * (First | *this)).GetSafeNormal();
		B = A ^ *this;
	}
};
inline const FVector FVector::ZeroVector(0.0, 0.0, 0.0), FVector::UpVector(0.0, 0.0, 1.0);

struct FColor
{
	uint8 R = 0, G = 0, B = 0, A = 255;
	FColor() = default;
	FColor(uint8 InR, uint8 InG, uint8 InB, uint8 InA = 255) : R(InR), G(InG), B(InB), A(InA) {}
	static FColor FromHex(const char* From)
	{
		const unsigned long All = std::strtoul(From, nullptr, 16);
		return FColor(static_cast<uint8>((All >> 16) & 255), static_cast<uint8>((All >> 8) & 255), static_cast<uint8>(All & 255));
	}
};

struct FLinearColor
{
	float R = 0.0f, G = 0.0f, B = 0.0f, A = 1.0f;
	FLinearColor() = default;
	FLinearColor(float InR, float InG, float InB, float InA = 1.0f) : R(InR), G(InG), B(InB), A(InA) {}
	explicit FLinearColor(const FColor& C) : R(In(C.R)), G(In(C.G)), B(In(C.B)) {}
	FLinearColor operator*(float S) const { return { R * S, G * S, B * S, A * S }; }
	FLinearColor operator+(const FLinearColor& C) const { return { R + C.R, G + C.G, B + C.B, A + C.A }; }
	FLinearColor operator-(const FLinearColor& C) const { return { R - C.R, G - C.G, B - C.B, A - C.A }; }
	FColor ToFColor(bool) const { return { Out(R), Out(G), Out(B), 255 }; }
	static float In(uint8 L) { const float C = static_cast<float>(L) / 255.0f; return C <= 0.04045f ? C / 12.92f : std::pow((C + 0.055f) / 1.055f, 2.4f); }
	static uint8 Out(float C) { const float V = C <= 0.0031308f ? C * 12.92f : 1.055f * std::pow(C, 1.0f / 2.4f) - 0.055f; return static_cast<uint8>(std::clamp(V, 0.0f, 1.0f) * 255.0f + 0.5f); }
};

template <class T>
struct TArray : std::vector<T>
{
	using std::vector<T>::vector;
	int32 Num() const { return static_cast<int32>(this->size()); }
	int32 Add(const T& One) { this->push_back(One); return Num() - 1; }
	T& AddDefaulted_GetRef() { this->emplace_back(); return this->back(); }
	void Append(std::initializer_list<T> Others) { this->insert(this->end(), Others.begin(), Others.end()); }
	T& Last() { return this->back(); }
	const T& Last() const { return this->back(); }
	T& operator[](int32 K) { return this->at(static_cast<size_t>(K)); }
	const T& operator[](int32 K) const { return this->at(static_cast<size_t>(K)); }
};
template <class T>
struct TConstArrayView
{
	const T* First = nullptr;
	size_t Many = 0;
	template <size_t N> TConstArrayView(const T (&All)[N]) : First(All), Many(N) {}
	const T* begin() const { return First; }
	const T* end() const { return First + Many; }
};
template <class T> using TFunctionRef = std::function<T>;

struct FString : std::string
{
	FString() = default;
	FString(const char* From) : std::string(From) {}
};
