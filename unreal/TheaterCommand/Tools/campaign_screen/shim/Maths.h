#pragma once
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
	TVec2 operator*(const TVec2& O) const { return {X * O.X, Y * O.Y}; }
	TVec2 operator/(const TVec2& O) const { return {X / O.X, Y / O.Y}; }
	bool IsZero() const { return X == 0 && Y == 0; }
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
	TVec2& operator*=(R S)
	{
		X *= S;
		Y *= S;
		return *this;
	}
	TVec2& operator*=(const TVec2& O)
	{
		X *= O.X;
		Y *= O.Y;
		return *this;
	}
	TVec2& operator/=(R S)
	{
		X /= S;
		Y /= S;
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
inline const FIntPoint FIntPoint::ZeroValue;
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
	FBox2D ShiftBy(const FVector2D& V) const { return FBox2D(Min + V, Max + V); }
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
	static float FInterpTo(float A, float B, float Step, float Speed)
	{
		if (Speed <= 0) return B;
		const float D = B - A;
		return D * D < 1e-8f ? B : A + D * std::min(std::max(Step * Speed, 0.0f), 1.0f);
	}
	static struct TVec3<double> VInterpTo(const struct TVec3<double>& A, const struct TVec3<double>& B, float Step, float Speed);
	static float FRandRange(float A, float B) { return A + (B - A) * (std::rand() / (float)RAND_MAX); }
	template <class T> static T Max(T A, T B) { return A >= B ? A : B; }
	template <class T> static T Min(T A, T B) { return A <= B ? A : B; }
	static double Max(double A, float B) { return Max<double>(A, B); }
	static double Max(float A, double B) { return Max<double>(A, B); }
	static double Min(double A, float B) { return Min<double>(A, B); }
	static double Min(float A, double B) { return Min<double>(A, B); }
	template <class T> static T Max3(T A, T B, T C) { return Max(Max(A, B), C); }
	template <class T> static T Min3(T A, T B, T C) { return Min(Min(A, B), C); }
	template <class T> static T Clamp(T V, T A, T B) { return Max(Min(V, B), A); }
	template <class T> static T DivideAndRoundUp(T V, T By) { return (V + By - 1) / By; }
	template <class A, class B, class C> static auto GetMappedRangeValueClamped(const A& From, const B& To, C V)
	{
		using T = std::common_type_t<decltype(From.X), decltype(To.X)>;
		const T Along = From.Y == From.X ? T(V < From.X ? 0 : 1) : T(Max(Min((T(V) - From.X) / (From.Y - From.X), T(1)), T(0)));
		return T(To.X + (To.Y - To.X) * Along);
	}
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
		return FString::Printf(TEXT("%02X%02X%02X%02X"), R, G, B, A);
	}
	FColor() {}
	FColor(EForceInit) : B(0), G(0), R(0), A(0) {}
	constexpr FColor(uint8 r, uint8 g, uint8 b, uint8 a = 255) : B(b), G(g), R(r), A(a) {}
	static FColor FromHex(const FString& H)
	{
		std::wstring S = H.S;
		if (!S.empty() && S[0] == '#') S = S.substr(1);
		unsigned V = (unsigned)wcstoul(S.c_str(), nullptr, 16);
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
	FLinearColor CopyWithNewOpacity(float NewA) const { return {R, G, B, NewA}; }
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
	static const FMatrix Identity;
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
	FQuat Inverse() const { return FQuat(-X, -Y, -Z, W); }
	FVector GetForwardVector() const { return RotateVector(FVector(1, 0, 0)); }
	FVector GetRightVector() const { return RotateVector(FVector(0, 1, 0)); }
	FVector GetUpVector() const { return RotateVector(FVector(0, 0, 1)); }
	FRotator Rotator() const
	{
		const FVector F = GetForwardVector(), U = GetUpVector(), R = GetRightVector();
		const double Deg = 180.0 / UE_DOUBLE_PI, Flat = std::sqrt(F.X * F.X + F.Y * F.Y);
		return FRotator(std::atan2(F.Z, Flat) * Deg, std::atan2(F.Y, F.X) * Deg, std::atan2(-R.Z, U.Z) * Deg);
	}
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
inline const FMatrix FMatrix::Identity(FVector(1, 0, 0), FVector(0, 1, 0), FVector(0, 0, 1), FVector(0, 0, 0));
struct FVector2DHalf
{
	float X = 0, Y = 0;
	FVector2DHalf() {}
	FVector2DHalf(float A, float B) : X(A), Y(B) {}
};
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
struct FIntRect
{
	FIntPoint Min, Max;
	FIntRect() {}
	FIntRect(FIntPoint A, FIntPoint B) : Min(A), Max(B) {}
	FIntRect(int32 a, int32 b, int32 c, int32 d) : Min(a, b), Max(c, d) {}
	int32 Width() const { return Max.X - Min.X; }
	int32 Height() const { return Max.Y - Min.Y; }
	FIntPoint Size() const { return FIntPoint(Width(), Height()); }
	int32 Area() const { return Width() * Height(); }
	bool IsEmpty() const { return Width() <= 0 || Height() <= 0; }
	bool Contains(const FIntPoint& P) const { return P.X >= Min.X && P.X < Max.X && P.Y >= Min.Y && P.Y < Max.Y; }
	void Union(const FIntRect& O)
	{
		Min.X = FMath::Min(Min.X, O.Min.X);
		Min.Y = FMath::Min(Min.Y, O.Min.Y);
		Max.X = FMath::Max(Max.X, O.Max.X);
		Max.Y = FMath::Max(Max.Y, O.Max.Y);
	}
	bool operator==(const FIntRect& O) const { return Min == O.Min && Max == O.Max; }
};
inline TVec3<double> FMath::VInterpTo(const TVec3<double>& A, const TVec3<double>& B, float Step, float Speed)
{
	if (Speed <= 0) return B;
	const FVector D = B - A;
	return D.SizeSquared() < 1e-4 ? B : A + D * std::min(std::max((double)Step * Speed, 0.0), 1.0);
}
