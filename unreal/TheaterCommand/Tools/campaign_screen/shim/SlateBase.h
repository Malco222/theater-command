// The stand-in for Slate, part one: geometry, colors, brushes, fonts, input, and what is drawn.
#pragma once
#include "CoreMinimal.h"
struct FVector4f
{
	float X = 0, Y = 0, Z = 0, W = 0;
	FVector4f() {}
	explicit FVector4f(float A) : X(A), Y(A), Z(A), W(A) {}
	FVector4f(float A, float B, float C, float D) : X(A), Y(B), Z(C), W(D) {}
	bool operator==(const FVector4f&) const = default;
};
struct FVector4
{
	double X = 0, Y = 0, Z = 0, W = 0;
	FVector4() {}
	FVector4(double A, double B, double C, double D = 1) : X(A), Y(B), Z(C), W(D) {}
	FVector4(const FVector& V, double D = 1) : X(V.X), Y(V.Y), Z(V.Z), W(D) {}
	operator FVector4f() const { return {(float)X, (float)Y, (float)Z, (float)W}; }
};
/** Slate's own pair of numbers: single precision, and taken for either of Unreal's two kinds. */
struct FSlateVec
{
	float X = 0, Y = 0;
	FSlateVec() {}
	FSlateVec(float A, float B) : X(A), Y(B) {}
	FSlateVec(const FVector2D& V) : X((float)V.X), Y((float)V.Y) {}
	FSlateVec(const FVector2f& V) : X(V.X), Y(V.Y) {}
	operator FVector2D() const { return FVector2D(X, Y); }
	explicit operator FVector2f() const { return FVector2f(X, Y); }
	FSlateVec operator*(float S) const { return {X * S, Y * S}; }
	FSlateVec operator/(float S) const { return {X / S, Y / S}; }
	FVector2D operator*(double S) const { return FVector2D(X * S, Y * S); }
	FVector2D operator*(const FVector2D& O) const { return FVector2D(X * O.X, Y * O.Y); }
	FSlateVec operator*(const FSlateVec& O) const { return {X * O.X, Y * O.Y}; }
	friend FSlateVec operator+(const FSlateVec& A, const FSlateVec& B) { return {A.X + B.X, A.Y + B.Y}; }
	friend FSlateVec operator-(const FSlateVec& A, const FSlateVec& B) { return {A.X - B.X, A.Y - B.Y}; }
	friend FVector2D operator+(const FSlateVec& A, const FVector2D& B) { return FVector2D(A.X + B.X, A.Y + B.Y); }
	friend FVector2D operator+(const FVector2D& A, const FSlateVec& B) { return FVector2D(A.X + B.X, A.Y + B.Y); }
	friend FVector2D operator-(const FSlateVec& A, const FVector2D& B) { return FVector2D(A.X - B.X, A.Y - B.Y); }
	friend FVector2D operator-(const FVector2D& A, const FSlateVec& B) { return FVector2D(A.X - B.X, A.Y - B.Y); }
	bool operator==(const FSlateVec& O) const { return X == O.X && Y == O.Y; }
	bool operator!=(const FSlateVec& O) const { return !(*this == O); }
	bool Equals(const FSlateVec& O, float E = 1e-4f) const { return std::fabs(X - O.X) <= E && std::fabs(Y - O.Y) <= E; }
	bool IsZero() const { return X == 0 && Y == 0; }
	bool IsNearlyZero(float E = 1e-4f) const { return std::fabs(X) <= E && std::fabs(Y) <= E; }
	float Size() const { return std::sqrt(X * X + Y * Y); }
	FString ToString() const { return FString::Printf(TEXT("X=%.3f Y=%.3f"), X, Y); }
};
typedef FSlateVec FDeprecateSlateVector2D;
/** What a widget answers when asked for its size: turns into the game's own vector, never out of one by itself. */
struct FSlateOut : FSlateVec
{
	explicit FSlateOut(const FSlateVec& V) : FSlateVec(V) {}
};
struct FMargin
{
	float Left = 0, Top = 0, Right = 0, Bottom = 0;
	FMargin() {}
	FMargin(float A) : Left(A), Top(A), Right(A), Bottom(A) {}
	FMargin(float A, float B) : Left(A), Top(B), Right(A), Bottom(B) {}
	FMargin(float A, float B, float C, float D) : Left(A), Top(B), Right(C), Bottom(D) {}
	FMargin(const FVector4f& V) : Left(V.X), Top(V.Y), Right(V.Z), Bottom(V.W) {}
	FMargin(const FVector4& V) : FMargin(FVector4f(V)) {}
	FMargin operator+(const FMargin& O) const { return {Left + O.Left, Top + O.Top, Right + O.Right, Bottom + O.Bottom}; }
	FMargin operator*(float S) const { return {Left * S, Top * S, Right * S, Bottom * S}; }
	bool operator==(const FMargin&) const = default;
	float Across() const { return Left + Right; }
	float Down() const { return Top + Bottom; }
	FSlateVec GetDesiredSize() const { return {Across(), Down()}; }
	FSlateVec GetTopLeft() const { return {Left, Top}; }
};
struct FMatrix2x2
{
	float M00 = 1, M01 = 0, M10 = 0, M11 = 1;
	FMatrix2x2() {}
	FMatrix2x2(float A, float B, float C, float D) : M00(A), M01(B), M10(C), M11(D) {}
	explicit FMatrix2x2(float S) : M00(S), M11(S) {}
	FSlateVec Turn(const FSlateVec& V) const { return {V.X * M00 + V.Y * M10, V.X * M01 + V.Y * M11}; }
	FMatrix2x2 Then(const FMatrix2x2& B) const { return {M00 * B.M00 + M01 * B.M10, M00 * B.M01 + M01 * B.M11, M10 * B.M00 + M11 * B.M10, M10 * B.M01 + M11 * B.M11}; }
	FMatrix2x2 Back() const
	{
		const float D = M00 * M11 - M01 * M10, I = D ? 1 / D : 0;
		return {M11 * I, -M01 * I, -M10 * I, M00 * I};
	}
};
struct FQuat2D
{
	float C, S;
	explicit FQuat2D(float R) : C(std::cos(R)), S(std::sin(R)) {}
	operator FMatrix2x2() const { return {C, S, -S, C}; }
};
struct FScale2D
{
	float X, Y;
	explicit FScale2D(float A) : X(A), Y(A) {}
	FScale2D(float A, float B) : X(A), Y(B) {}
};
struct FSlateLayoutTransform
{
	float Scale = 1;
	FSlateVec Shift;
	explicit FSlateLayoutTransform(float S = 1, const FSlateVec& V = {}) : Scale(S), Shift(V) {}
	explicit FSlateLayoutTransform(const FSlateVec& V) : Shift(V) {}
	explicit FSlateLayoutTransform(const FVector2D& V) : Shift(V) {}
	explicit FSlateLayoutTransform(const FVector2f& V) : Shift(V) {}
	FSlateVec TransformPoint(const FSlateVec& P) const { return P * Scale + Shift; }
	FSlateVec TransformVector(const FSlateVec& P) const { return P * Scale; }
	FSlateLayoutTransform Then(const FSlateLayoutTransform& O) const { return FSlateLayoutTransform(Scale * O.Scale, O.TransformPoint(Shift)); }
	FSlateVec GetTranslation() const { return Shift; }
	float GetScale() const { return Scale; }
};
struct FSlateRenderTransform
{
	FMatrix2x2 M;
	FSlateVec T;
	FSlateRenderTransform() {}
	explicit FSlateRenderTransform(const FMatrix2x2& A, const FSlateVec& B = {}) : M(A), T(B) {}
	explicit FSlateRenderTransform(const FQuat2D& A, const FSlateVec& B = {}) : M(A), T(B) {}
	explicit FSlateRenderTransform(const FScale2D& A, const FSlateVec& B = {}) : M(A.X, 0, 0, A.Y), T(B) {}
	explicit FSlateRenderTransform(float S, const FSlateVec& B = {}) : M(S), T(B) {}
	explicit FSlateRenderTransform(const FVector2D& B) : T(B) {}
	explicit FSlateRenderTransform(const FVector2f& B) : T(B) {}
	explicit FSlateRenderTransform(const FSlateLayoutTransform& L) : M(L.Scale), T(L.Shift) {}
	FSlateVec TransformPoint(const FSlateVec& P) const { return M.Turn(P) + T; }
	FSlateVec TransformVector(const FSlateVec& P) const { return M.Turn(P); }
	FSlateRenderTransform Then(const FSlateRenderTransform& O) const { return FSlateRenderTransform(M.Then(O.M), O.TransformPoint(T)); }
	FSlateRenderTransform Inverse() const
	{
		const FMatrix2x2 B = M.Back();
		const FSlateVec W = B.Turn(T);
		return FSlateRenderTransform(B, FSlateVec(-W.X, -W.Y));
	}
	FSlateVec GetTranslation() const { return T; }
	const FMatrix2x2& GetMatrix() const { return M; }
};
template <class V> auto TransformPoint(const FSlateRenderTransform& T, const V& P) { return T.TransformPoint(FSlateVec(P)); }
template <class V> auto TransformPoint(const FSlateLayoutTransform& T, const V& P) { return T.TransformPoint(FSlateVec(P)); }
inline FSlateRenderTransform Concatenate(const FSlateRenderTransform& A, const FSlateRenderTransform& B) { return A.Then(B); }
inline FSlateLayoutTransform Concatenate(const FSlateLayoutTransform& A, const FSlateLayoutTransform& B) { return A.Then(B); }
struct FSlateRect
{
	float Left = -1, Top = -1, Right = -1, Bottom = -1;
	FSlateRect() {}
	FSlateRect(float A, float B, float C, float D) : Left(A), Top(B), Right(C), Bottom(D) {}
	FSlateRect(const FSlateVec& A, const FSlateVec& B) : Left(A.X), Top(A.Y), Right(B.X), Bottom(B.Y) {}
	static FSlateRect FromPointAndExtent(const FSlateVec& A, const FSlateVec& B) { return {A, A + B}; }
	bool IsValid() const { return !(Left == -1 && Right == -1 && Bottom == -1 && Top == -1) && Right >= Left && Bottom >= Top; }
	bool IsEmpty() const { return Right <= Left || Bottom <= Top; }
	FSlateVec GetSize() const { return {Right - Left, Bottom - Top}; }
	FSlateVec GetCenter() const { return {(Left + Right) / 2, (Top + Bottom) / 2}; }
	FSlateVec GetTopLeft() const { return {Left, Top}; }
	FSlateVec GetTopRight() const { return {Right, Top}; }
	FSlateVec GetBottomLeft() const { return {Left, Bottom}; }
	FSlateVec GetBottomRight() const { return {Right, Bottom}; }
	float GetArea() const { return (Right - Left) * (Bottom - Top); }
	bool ContainsPoint(const FSlateVec& P) const { return P.X >= Left && P.X <= Right && P.Y >= Top && P.Y <= Bottom; }
	FSlateRect IntersectionWith(const FSlateRect& O) const
	{
		FSlateRect I(std::max(Left, O.Left), std::max(Top, O.Top), std::min(Right, O.Right), std::min(Bottom, O.Bottom));
		return I.Bottom < I.Top || I.Right < I.Left ? FSlateRect(0, 0, 0, 0) : I;
	}
	FSlateRect ExtendBy(const FMargin& M) const { return {Left - M.Left, Top - M.Top, Right + M.Right, Bottom + M.Bottom}; }
	FSlateRect InsetBy(const FMargin& M) const { return {Left + M.Left, Top + M.Top, Right - M.Right, Bottom - M.Bottom}; }
	FSlateRect OffsetBy(const FSlateVec& V) const { return {Left + V.X, Top + V.Y, Right + V.X, Bottom + V.Y}; }
	FSlateRect Expand(const FSlateRect& O) const { return {std::min(Left, O.Left), std::min(Top, O.Top), std::max(Right, O.Right), std::max(Bottom, O.Bottom)}; }
	static bool DoRectanglesIntersect(const FSlateRect& A, const FSlateRect& B) { return !(B.Left > A.Right || A.Left > B.Right || B.Top > A.Bottom || A.Top > B.Bottom); }
	static bool IsRectangleContained(const FSlateRect& A, const FSlateRect& B) { return A.Left <= B.Left && A.Right >= B.Right && A.Top <= B.Top && A.Bottom >= B.Bottom; }
	bool operator==(const FSlateRect&) const = default;
};
struct FPaintGeometry
{
	FSlateVec Size;
	FSlateLayoutTransform Lay;
	FSlateRenderTransform Turn; // (local to the screen)
	float DrawScale = 1;
	FSlateVec GetLocalSize() const { return Size; }
	const FSlateRenderTransform& GetAccumulatedRenderTransform() const { return Turn; }
};
struct FGeometry
{
	FSlateVec Size;
	float Scale = 1;
	FSlateVec AbsolutePosition, Position;
	FSlateRenderTransform Turn;
	bool bTurned = false;
	FGeometry() {}
	static FGeometry MakeRoot(const FSlateVec& S, const FSlateLayoutTransform& L)
	{
		FGeometry G;
		G.Size = S;
		G.Scale = L.Scale;
		G.AbsolutePosition = L.Shift;
		G.Turn = FSlateRenderTransform(L);
		return G;
	}
	FGeometry MakeChild(const FSlateVec& S, const FSlateLayoutTransform& L) const
	{
		FGeometry G;
		G.Size = S;
		G.Scale = Scale * L.Scale;
		G.Position = L.Shift;
		G.AbsolutePosition = L.Shift * Scale + AbsolutePosition;
		G.Turn = FSlateRenderTransform(L).Then(Turn);
		G.bTurned = bTurned;
		return G;
	}
	FGeometry MakeChild(const FSlateVec& S, const FSlateLayoutTransform& L, const FSlateRenderTransform& R, const FSlateVec& Pivot = {0.5f, 0.5f}) const
	{
		FGeometry G = MakeChild(S, L);
		const FSlateVec P(S.X * Pivot.X, S.Y * Pivot.Y);
		G.Turn = FSlateRenderTransform(FVector2D(-P.X, -P.Y)).Then(R).Then(FSlateRenderTransform(FVector2D(P))).Then(FSlateRenderTransform(L)).Then(Turn);
		G.bTurned = true;
		return G;
	}
	FGeometry MakeChild(const FSlateVec& Offset, const FSlateVec& S, float ChildScale = 1) const { return MakeChild(S, FSlateLayoutTransform(ChildScale, Offset)); }
	FGeometry MakeChild(const FSlateRenderTransform& R, const FSlateVec& Pivot = {0.5f, 0.5f}) const { return MakeChild(Size, FSlateLayoutTransform(), R, Pivot); }
	FSlateVec GetLocalSize() const { return Size; }
	FSlateVec GetAbsolutePosition() const { return Turn.TransformPoint({0, 0}); }
	FSlateVec GetAbsoluteSize() const { return Turn.TransformVector(Size); }
	FSlateVec GetDrawSize() const { return Size * Scale; }
	FSlateVec GetAbsolutePositionAtCoordinates(const FVector2D& C) const { return Turn.TransformPoint({(float)(Size.X * C.X), (float)(Size.Y * C.Y)}); }
	FSlateVec GetLocalPositionAtCoordinates(const FVector2D& C) const { return Position + FSlateVec((float)(Size.X * C.X), (float)(Size.Y * C.Y)); }
	FSlateVec AbsoluteToLocal(const FSlateVec& P) const { return Turn.Inverse().TransformPoint(P); }
	FSlateVec LocalToAbsolute(const FSlateVec& P) const { return Turn.TransformPoint(P); }
	bool IsUnderLocation(const FSlateVec& P) const
	{
		const FSlateVec L = AbsoluteToLocal(P);
		return L.X >= 0 && L.Y >= 0 && L.X < Size.X && L.Y < Size.Y;
	}
	FSlateRect Bounds(const FSlateRect& L) const
	{
		const FSlateVec C[4] = {Turn.TransformPoint({L.Left, L.Top}), Turn.TransformPoint({L.Right, L.Top}), Turn.TransformPoint({L.Left, L.Bottom}), Turn.TransformPoint({L.Right, L.Bottom})};
		FSlateRect R(C[0], C[0]);
		for (const FSlateVec& P : C) R = R.Expand(FSlateRect(P, P));
		return R;
	}
	FSlateRect GetLayoutBoundingRect() const { return {AbsolutePosition, AbsolutePosition + Size * Scale}; }
	FSlateRect GetRenderBoundingRect() const { return Bounds({0, 0, Size.X, Size.Y}); }
	FSlateRect GetRenderBoundingRect(const FSlateRect& L) const { return Bounds(L); }
	FSlateLayoutTransform GetAccumulatedLayoutTransform() const { return FSlateLayoutTransform(Scale, AbsolutePosition); }
	const FSlateRenderTransform& GetAccumulatedRenderTransform() const { return Turn; }
	bool HasRenderTransform() const { return bTurned; }
	FPaintGeometry ToPaintGeometry() const { return {Size, GetAccumulatedLayoutTransform(), Turn, Scale}; }
	FPaintGeometry ToPaintGeometry(const FSlateVec& S, const FSlateLayoutTransform& L) const { return MakeChild(S, L).ToPaintGeometry(); }
	FPaintGeometry ToPaintGeometry(const FSlateLayoutTransform& L) const { return MakeChild(Size, L).ToPaintGeometry(); }
	FPaintGeometry ToPaintGeometry(const FSlateVec& S, const FSlateLayoutTransform& L, const FSlateRenderTransform& R, const FSlateVec& P = {0.5f, 0.5f}) const { return MakeChild(S, L, R, P).ToPaintGeometry(); }
	FPaintGeometry ToPaintGeometry(const FSlateVec& Offset, const FSlateVec& S, float Sc = 1) const { return MakeChild(S, FSlateLayoutTransform(Sc, Offset)).ToPaintGeometry(); }
	FPaintGeometry ToOffsetPaintGeometry(const FSlateVec& O) const { return ToPaintGeometry(FSlateLayoutTransform(O)); }
	FPaintGeometry ToInflatedPaintGeometry(const FSlateVec& G) const { return ToPaintGeometry(Size + G * 2.0f, FSlateLayoutTransform(FSlateVec(-G.X, -G.Y))); }
	bool operator==(const FGeometry& O) const { return Size == O.Size && Scale == O.Scale && AbsolutePosition == O.AbsolutePosition; }
};
// ---- how a widget is styled on its way down ----
struct FWidgetStyle
{
	FLinearColor Tint = FLinearColor(1, 1, 1, 1), Fore = FLinearColor(0, 0, 0, 1);
	FWidgetStyle& BlendColorAndOpacityTint(const FLinearColor& C) { Tint = Tint * C; return *this; }
	FWidgetStyle& BlendOpacity(float O) { Tint.A *= O; return *this; }
	FWidgetStyle& SetForegroundColor(const FLinearColor& C) { Fore = C; return *this; }
	FWidgetStyle& SetForegroundColor(const struct FSlateColor& C);
	template <class T> FWidgetStyle& SetForegroundColor(const T& C) { return SetForegroundColor(C.Get()); }
	const FLinearColor& GetColorAndOpacityTint() const { return Tint; }
	const FLinearColor& GetForegroundColor() const { return Fore; }
	const FLinearColor& GetSubduedForegroundColor() const { return Fore; }
};
struct FSlateColor
{
	FLinearColor C = FLinearColor(1, 1, 1, 1);
	bool bFore = false;
	FSlateColor() {}
	FSlateColor(const FLinearColor& A) : C(A) {}
	static FSlateColor UseForeground() { FSlateColor O; O.bFore = true; return O; }
	static FSlateColor UseSubduedForeground() { return UseForeground(); }
	FLinearColor GetColor(const FWidgetStyle& S) const { return bFore ? S.Fore : C; }
	FLinearColor GetSpecifiedColor() const { return C; }
	bool IsColorSpecified() const { return !bFore; }
	bool operator==(const FSlateColor& O) const { return C == O.C && bFore == O.bFore; }
};
inline FWidgetStyle& FWidgetStyle::SetForegroundColor(const FSlateColor& C) { Fore = C.GetColor(*this); return *this; }
// ---- brushes ----
namespace ESlateBrushDrawType
{
enum Type
{
	NoDrawType,
	Box,
	Border,
	Image,
	RoundedBox
};
}
namespace ESlateBrushTileType
{
enum Type
{
	NoTile,
	Horizontal,
	Vertical,
	Both
};
}
namespace ESlateBrushMirrorType
{
enum Type
{
	NoMirror,
	Horizontal,
	Vertical,
	Both
};
}
namespace ESlateBrushImageType
{
enum Type
{
	NoImage,
	FullColor,
	Linear,
	Vector
};
}
namespace ESlateBrushRoundingType
{
enum Type
{
	FixedRadius,
	HalfHeightRadius
};
}
struct FSlateBrushOutlineSettings
{
	FVector4f CornerRadii;
	FSlateColor Color = FSlateColor(FLinearColor(0, 0, 0, 0));
	float Width = 0;
	ESlateBrushRoundingType::Type RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	bool bUseBrushTransparency = false;
	FSlateBrushOutlineSettings() {}
	FSlateBrushOutlineSettings(float R) : CornerRadii(R), RoundingType(ESlateBrushRoundingType::FixedRadius) {}
	FSlateBrushOutlineSettings(const FVector4f& R) : CornerRadii(R), RoundingType(ESlateBrushRoundingType::FixedRadius) {}
	FSlateBrushOutlineSettings(const FVector4& R) : CornerRadii(R), RoundingType(ESlateBrushRoundingType::FixedRadius) {}
	FSlateBrushOutlineSettings(const FSlateColor& C, float W) : Color(C), Width(W) {}
	FSlateBrushOutlineSettings(float R, const FSlateColor& C, float W) : CornerRadii(R), Color(C), Width(W), RoundingType(ESlateBrushRoundingType::FixedRadius) {}
	FSlateBrushOutlineSettings(const FVector4f& R, const FSlateColor& C, float W) : CornerRadii(R), Color(C), Width(W), RoundingType(ESlateBrushRoundingType::FixedRadius) {}
	FSlateBrushOutlineSettings(const FVector4& R, const FSlateColor& C, float W) : CornerRadii(R), Color(C), Width(W), RoundingType(ESlateBrushRoundingType::FixedRadius) {}
};
class UObject;
struct FBox2f
{
	FVector2f Min, Max;
	bool bIsValid = false;
	FBox2f() : Min(0, 0), Max(0, 0) {}
	FBox2f(EForceInit) : FBox2f() {}
	FBox2f(const FVector2f& A, const FVector2f& B) : Min(A), Max(B), bIsValid(true) {}
	explicit FBox2f(const FBox2D& B) : Min(B.Min), Max(B.Max), bIsValid(B.bIsValid) {}
	FVector2f GetSize() const { return Max - Min; }
};
struct FSlateShaderResourceProxy
{
	FVector2f StartUV = {0, 0};
	FVector2f SizeUV = {1, 1};
};
struct FSlateBrush;
struct FSlateResourceHandle
{
	const FSlateBrush* B = nullptr;
	const FSlateShaderResourceProxy* GetResourceProxy() const { return nullptr; }
	bool IsValid() const { return B != nullptr; }
};
struct FSlateBrush
{
	mutable FSlateResourceHandle Handle; // (points back at this brush whenever it is asked for)
	const FSlateResourceHandle& GetRenderingResource() const
	{
		Handle.B = this;
		return Handle;
	}
	FSlateVec ImageSize = {32, 32};
	FMargin Margin;
	FSlateColor TintColor;
	FSlateBrushOutlineSettings OutlineSettings;
	ESlateBrushDrawType::Type DrawAs = ESlateBrushDrawType::Image;
	ESlateBrushTileType::Type Tiling = ESlateBrushTileType::NoTile;
	ESlateBrushMirrorType::Type Mirroring = ESlateBrushMirrorType::NoMirror;
	ESlateBrushImageType::Type ImageType = ESlateBrushImageType::NoImage;
	UObject* Res = nullptr;
	FName ResName;
	FBox2f UVRegion;
	virtual ~FSlateBrush() {}
	FSlateBrush() {}
	FSlateBrush(const FSlateBrush&) = default;
	FSlateBrush& operator=(const FSlateBrush&) = default;
	FLinearColor GetTint(const FWidgetStyle& S) const { return TintColor.GetColor(S); }
	FSlateVec GetImageSize() const { return ImageSize; }
	void SetImageSize(const FSlateVec& S) { ImageSize = S; }
	FMargin GetMargin() const { return Margin; }
	ESlateBrushDrawType::Type GetDrawType() const { return DrawAs; }
	void SetResourceObject(UObject* O) { Res = O; }
	UObject* GetResourceObject() const { return Res; }
	FName GetResourceName() const { return ResName; }
	void SetUVRegion(const FBox2f& B) { UVRegion = B; }
	void SetUVRegion(const FBox2D& B) { UVRegion = FBox2f(B); }
	const FBox2f& GetUVRegion() const { return UVRegion; }
	bool HasUObject() const { return Res != nullptr; }
};
struct FSlateNoResource : FSlateBrush
{
	FSlateNoResource(const FSlateVec& S = {16, 16})
	{
		ImageSize = S;
		DrawAs = ESlateBrushDrawType::NoDrawType;
	}
};
struct FSlateColorBrush : FSlateBrush
{
	FSlateColorBrush(const FLinearColor& C) { TintColor = C; ImageSize = {1, 1}; }
	FSlateColorBrush(const FSlateColor& C) { TintColor = C; ImageSize = {1, 1}; }
	FSlateColorBrush(const FColor& C) { TintColor = FLinearColor(C); ImageSize = {1, 1}; }
};
struct FSlateRoundedBoxBrush : FSlateBrush
{
	void Set(const FSlateColor& C, const FSlateBrushOutlineSettings& O, const FSlateVec& S)
	{
		TintColor = C;
		OutlineSettings = O;
		ImageSize = S;
		DrawAs = ESlateBrushDrawType::RoundedBox;
	}
	FSlateRoundedBoxBrush(const FSlateColor& C, float R, const FSlateVec& S = {32, 32}) { Set(C, FSlateBrushOutlineSettings(R), S); }
	FSlateRoundedBoxBrush(const FLinearColor& C, float R, const FSlateVec& S = {32, 32}) { Set(C, FSlateBrushOutlineSettings(R), S); }
	FSlateRoundedBoxBrush(const FLinearColor& C, const FVector4f& R, const FSlateVec& S = {32, 32}) { Set(C, FSlateBrushOutlineSettings(R), S); }
	FSlateRoundedBoxBrush(const FLinearColor& C, const FVector4& R, const FSlateVec& S = {32, 32}) { Set(C, FSlateBrushOutlineSettings(R), S); }
	FSlateRoundedBoxBrush(const FLinearColor& C, float R, const FLinearColor& O, float W, const FSlateVec& S = {32, 32}) { Set(C, FSlateBrushOutlineSettings(R, FSlateColor(O), W), S); }
	FSlateRoundedBoxBrush(const FLinearColor& C, const FVector4f& R, const FLinearColor& O, float W, const FSlateVec& S = {32, 32}) { Set(C, FSlateBrushOutlineSettings(R, FSlateColor(O), W), S); }
	FSlateRoundedBoxBrush(const FLinearColor& C, const FVector4& R, const FLinearColor& O, float W, const FSlateVec& S = {32, 32}) { Set(C, FSlateBrushOutlineSettings(R, FSlateColor(O), W), S); }
};
// ---- fonts ----
enum class EFontHinting : uint8 { Default, Auto, AutoLight, Monochrome, None };
enum class EFontLoadingPolicy : uint8 { LazyLoad, Stream, Inline };
enum class EFontLayoutMethod : uint8 { Metrics, BoundingBox };
struct FFontData
{
	FString File;
	int32 SubFace = 0;
	FFontData() {}
	FFontData(const FString& F, EFontHinting = EFontHinting::Default, EFontLoadingPolicy = EFontLoadingPolicy::LazyLoad, int32 S = 0) : File(F), SubFace(S) {}
	void SetFaceIndex(int32 K) { SubFace = K; }
	const FString& GetFontFilename() const { return File; }
};
struct FTypefaceEntry
{
	FName Name;
	FFontData Font;
	FTypefaceEntry() {}
	explicit FTypefaceEntry(const FName& N) : Name(N) {}
	FTypefaceEntry(const FName& N, const FString& F, EFontHinting = EFontHinting::Default, EFontLoadingPolicy = EFontLoadingPolicy::LazyLoad) : Name(N), Font(F) {}
};
struct FTypeface
{
	TArray<FTypefaceEntry> Fonts;
	FTypeface& AppendFont(const FName& N, const FString& F, EFontHinting = EFontHinting::Default, EFontLoadingPolicy = EFontLoadingPolicy::LazyLoad) { Fonts.Add(FTypefaceEntry(N, F)); return *this; }
};
struct FCompositeFallbackFont
{
	FTypeface Typeface;
	float ScalingFactor = 1;
};
struct FCompositeFont
{
	FTypeface DefaultTypeface;
	FCompositeFallbackFont FallbackTypeface;
	FCompositeFont() {}
	FCompositeFont(const FName& N, const FString& F, EFontHinting H, EFontLoadingPolicy P) { DefaultTypeface.AppendFont(N, F, H, P); }
};
struct FStandaloneCompositeFont : FCompositeFont
{
	using FCompositeFont::FCompositeFont;
};
struct FFontOutlineSettings
{
	int32 OutlineSize = 0;
	bool bSeparateFillAlpha = false, bApplyOutlineToDropShadows = false, bMiteredCorners = false;
	UObject* OutlineMaterial = nullptr;
	FLinearColor OutlineColor = FLinearColor(0, 0, 0, 1);
	FFontOutlineSettings() {}
	FFontOutlineSettings(int32 S, const FLinearColor& C) : OutlineSize(S), OutlineColor(C) {}
	static FFontOutlineSettings NoOutline;
};
struct FSlateFontInfo
{
	const UObject* FontObject = nullptr;
	FFontOutlineSettings OutlineSettings;
	TSharedPtr<const FCompositeFont> CompositeFont;
	FName TypefaceFontName;
	float Size = 10;
	int32 LetterSpacing = 0;
	float SkewAmount = 0;
	FSlateFontInfo() {}
	FSlateFontInfo(TSharedPtr<const FCompositeFont> F, float S, const FName& N = FName()) : CompositeFont(F), TypefaceFontName(N), Size(S) {}
	FSlateFontInfo(TSharedPtr<const FCompositeFont> F, float S, const FName& N, const FFontOutlineSettings& O) : OutlineSettings(O), CompositeFont(F), TypefaceFontName(N), Size(S) {}
	FSlateFontInfo(const FString& File, int32 S) : Size((float)S)
	{
		auto C = MakeShared<FStandaloneCompositeFont>();
		C->DefaultTypeface.AppendFont(FName(), File);
		CompositeFont = C;
	}
	bool HasValidFont() const { return CompositeFont.IsValid(); }
	const FCompositeFont* GetCompositeFont() const { return CompositeFont.Get(); }
	bool operator==(const FSlateFontInfo& O) const { return CompositeFont == O.CompositeFont && TypefaceFontName == O.TypefaceFontName && Size == O.Size && LetterSpacing == O.LetterSpacing; }
	bool IsIdentialToForCaching(const FSlateFontInfo& O) const { return *this == O; }
	float GetClampSize() const { return Size; }
};
struct FSlateFontMeasure
{
	FSlateVec Measure(const FString& T, const FSlateFontInfo& F, float Scale = 1) const;
	FSlateVec Measure(const TCHAR* T, const FSlateFontInfo& F, float Scale = 1) const { return Measure(FString(T), F, Scale); }
	FSlateVec Measure(const FText& T, const FSlateFontInfo& F, float Scale = 1) const { return Measure(T.S, F, Scale); }
	FSlateVec Measure(const FStringView& T, const FSlateFontInfo& F, float Scale = 1) const { return Measure(FString(T), F, Scale); }
	FSlateVec Measure(const FString& T, int32 A, int32 B, const FSlateFontInfo& F, bool = false, float Scale = 1) const { return Measure(T.Mid(A, B - A), F, Scale); }
	uint16 GetMaxCharacterHeight(const FSlateFontInfo& F, float Scale = 1) const;
	int16 GetBaseline(const FSlateFontInfo& F, float Scale = 1) const;
};
struct FSlateRenderer
{
	TSharedRef<FSlateFontMeasure> GetFontMeasureService() const;
	bool HasLostDevice() const { return false; }
	template <class... X> void ReleaseDynamicResource(X&&...) {}
	struct FSlateResourceHandle GetResourceHandle(const FSlateBrush& B);
};
inline FSlateResourceHandle FSlateRenderer::GetResourceHandle(const FSlateBrush& B) { return {&B}; }
// ---- what is drawn ----
enum class ESlateDrawEffect : uint8
{
	None = 0,
	NoBlending = 1,
	PreMultipliedAlpha = 2,
	NoGamma = 4,
	InvertAlpha = 8,
	NoPixelSnapping = 16,
	DisabledEffect = 32,
	IgnoreTextureAlpha = 64,
	ReverseGamma = 128
};
ENUM_CLASS_FLAGS(ESlateDrawEffect)
enum class EWidgetClipping : uint8 { Inherit, ClipToBounds, ClipToBoundsWithoutIntersecting, ClipToBoundsAlways, OnDemand };
enum class EWidgetPixelSnapping : uint8 { Inherit, Disabled, SnapToPixel };
enum EOrientation { Orient_Horizontal, Orient_Vertical };
enum EHorizontalAlignment { HAlign_Fill, HAlign_Left, HAlign_Center, HAlign_Right };
enum EVerticalAlignment { VAlign_Fill, VAlign_Top, VAlign_Center, VAlign_Bottom };
struct FSlateGradientStop
{
	FSlateVec Position;
	FLinearColor Color;
	FSlateGradientStop(const FSlateVec& P, const FLinearColor& C) : Position(P), Color(C) {}
	FSlateGradientStop() {}
};
enum class ESlateVertexRounding : uint8 { Disabled, Enabled };
struct FSlateVertex
{
	FVector4f TexCoords;
	FSlateVec MaterialTexCoords;
	FSlateVec Position;
	FColor Color;
	template <ESlateVertexRounding R, class P, class U> static FSlateVertex Make(const FSlateRenderTransform& T, const P& At, const U& Uv, const FColor& C)
	{
		FSlateVertex V;
		V.Position = T.TransformPoint(FSlateVec(At));
		const FSlateVec W(Uv);
		V.TexCoords = FVector4f(W.X, W.Y, 1, 1);
		V.Color = C;
		return V;
	}
};
typedef uint32 SlateIndex;
struct FDrawn
{
	enum EKind { Box, Text, Lines, Gradient, Verts } Kind;
	int32 Layer, Order;
	FPaintGeometry On;
	FSlateRect Clip;
	bool bClip = false;
	ESlateDrawEffect Effect = ESlateDrawEffect::None;
	FLinearColor Ink;
	FSlateBrush Brush;
	FString Words;
	FSlateFontInfo Font;
	TArray<FSlateVec> Points;
	float Thick = 1;
	TArray<FSlateGradientStop> Stops;
	EOrientation Way = Orient_Horizontal;
	FVector4f Round;
	TArray<FSlateVertex> Corners;
	TArray<SlateIndex> Order3;
	const class SWidget* By = nullptr;
};
struct FSlateWindowElementList
{
	std::vector<FDrawn> All;
	std::vector<FSlateRect> Clips;
	const class SWidget* Now = nullptr;
	FDrawn& Next(FDrawn::EKind K, int32 L, const FPaintGeometry& G, ESlateDrawEffect E, const FLinearColor& C)
	{
		All.emplace_back();
		FDrawn& D = All.back();
		D.Kind = K;
		D.Layer = L;
		D.Order = (int32)All.size();
		D.On = G;
		D.Effect = E;
		D.Ink = C;
		D.By = Now;
		if (!Clips.empty())
		{
			D.bClip = true;
			D.Clip = Clips.back();
		}
		return D;
	}
	void PushClip(const struct FSlateClippingZone& Z);
	void PopClip() { Clips.pop_back(); }
	class SWindow* GetPaintWindow() const { return nullptr; }
};
struct FSlateClippingZone
{
	FSlateRect R;
	bool bMeets = true;
	explicit FSlateClippingZone(const FGeometry& G) : R(G.GetRenderBoundingRect()) {}
	explicit FSlateClippingZone(const FSlateRect& A) : R(A) {}
	explicit FSlateClippingZone(const FPaintGeometry& G) : R(G.Turn.TransformPoint({0, 0}), G.Turn.TransformPoint(G.Size)) {}
	void SetShouldIntersectParent(bool b) { bMeets = b; }
};
inline void FSlateWindowElementList::PushClip(const FSlateClippingZone& Z) { Clips.push_back(Clips.empty() || !Z.bMeets ? Z.R : Clips.back().IntersectionWith(Z.R)); }
struct FSlateDrawElement
{
	using L = FSlateWindowElementList;
	static void MakeBox(L& O, uint32 Layer, const FPaintGeometry& G, const FSlateBrush* B, ESlateDrawEffect E = ESlateDrawEffect::None, const FLinearColor& C = FLinearColor(1, 1, 1, 1))
	{
		if (!B || B->DrawAs == ESlateBrushDrawType::NoDrawType) return;
		const FSlateBrushOutlineSettings& Rim = B->OutlineSettings; // (an empty box with a rim is drawn, and the rim keeps its own color)
		if (C.A <= 0 && !(B->DrawAs == ESlateBrushDrawType::RoundedBox && Rim.Width > 0 && !Rim.bUseBrushTransparency && Rim.Color.C.A > 0)) return;
		O.Next(FDrawn::Box, Layer, G, E, C).Brush = *B;
	}
	static void MakeText(L& O, uint32 Layer, const FPaintGeometry& G, const FString& T, const FSlateFontInfo& F, ESlateDrawEffect E = ESlateDrawEffect::None, const FLinearColor& C = FLinearColor(1, 1, 1, 1))
	{
		if (C.A <= 0 || T.IsEmpty()) return;
		FDrawn& D = O.Next(FDrawn::Text, Layer, G, E, C);
		D.Words = T;
		D.Font = F;
	}
	static void MakeText(L& O, uint32 Layer, const FPaintGeometry& G, const FText& T, const FSlateFontInfo& F, ESlateDrawEffect E = ESlateDrawEffect::None, const FLinearColor& C = FLinearColor(1, 1, 1, 1)) { MakeText(O, Layer, G, T.S, F, E, C); }
	static void MakeLines(L& O, uint32 Layer, const FPaintGeometry& G, std::initializer_list<FVector2D> P, ESlateDrawEffect E = ESlateDrawEffect::None, const FLinearColor& C = FLinearColor(1, 1, 1, 1), bool bSmooth = true, float Th = 1)
	{
		MakeLines(O, Layer, G, TArray<FVector2D>(P), E, C, bSmooth, Th);
	}
	template <class V> static void MakeLines(L& O, uint32 Layer, const FPaintGeometry& G, const TArray<V>& P, ESlateDrawEffect E = ESlateDrawEffect::None, const FLinearColor& C = FLinearColor(1, 1, 1, 1), bool = true, float Th = 1)
	{
		if (C.A <= 0 || P.Num() < 2) return;
		FDrawn& D = O.Next(FDrawn::Lines, Layer, G, E, C);
		for (const V& Q : P) D.Points.Add(FSlateVec(Q));
		D.Thick = Th;
	}
	static void MakeGradient(L& O, uint32 Layer, const FPaintGeometry& G, TArray<FSlateGradientStop> S, EOrientation W, ESlateDrawEffect E = ESlateDrawEffect::None, FVector4f R = FVector4f(0.0f))
	{
		FDrawn& D = O.Next(FDrawn::Gradient, Layer, G, E, FLinearColor(1, 1, 1, 1));
		D.Stops = S;
		D.Way = W;
		D.Round = R;
	}
	static void MakeCustomVerts(L& O, uint32 Layer, const FSlateResourceHandle& H, const TArray<FSlateVertex>& V, const TArray<SlateIndex>& I, void*, uint32, uint32, ESlateDrawEffect E = ESlateDrawEffect::None)
	{
		FDrawn& D = O.Next(FDrawn::Verts, Layer, FPaintGeometry(), E, FLinearColor(1, 1, 1, 1));
		if (H.B) D.Brush = *H.B;
		D.Corners = V;
		D.Order3 = I;
	}
};
// ---- keys and the pointer ----
struct FKey
{
	FName N;
	FKey() {}
	FKey(const FName& A) : N(A) {}
	FKey(const TCHAR* A) : N(A) {}
	bool IsValid() const { return !N.IsNone(); }
	bool operator==(const FKey& O) const { return N == O.N; }
	bool operator!=(const FKey& O) const { return !(N == O.N); }
	bool operator<(const FKey& O) const { return N < O.N; }
	FName GetFName() const { return N; }
	FString ToString() const { return N.ToString(); }
	FText GetDisplayName(bool = true) const { return FText::FromName(N); }
	bool IsMouseButton() const { return N.S.EndsWith(TEXT("MouseButton")); }
	bool IsGamepadKey() const { return N.S.StartsWith(TEXT("Gamepad")); }
	bool IsTouch() const { return false; }
	bool IsAxis1D() const { return false; }
	bool IsAxis2D() const { return false; }
	bool IsAxis3D() const { return false; }
	bool IsAnalog() const { return false; }
	bool IsModifierKey() const { return N.S.EndsWith(TEXT("Shift")) || N.S.EndsWith(TEXT("Control")) || N.S.EndsWith(TEXT("Alt")) || N.S.EndsWith(TEXT("Command")); }
};
inline uint32 GetTypeHash(const FKey& K) { return GetTypeHash(K.N); }
#define THE_KEYS(X)                                                                                                                                            \
	X(AnyKey) X(MouseX) X(MouseY) X(MouseWheelAxis) X(MouseScrollUp) X(MouseScrollDown) X(LeftMouseButton) X(RightMouseButton) X(MiddleMouseButton)            \
	X(ThumbMouseButton) X(ThumbMouseButton2) X(BackSpace) X(Tab) X(Enter) X(Pause) X(CapsLock) X(Escape) X(SpaceBar) X(PageUp) X(PageDown) X(End) X(Home)       \
	X(Left) X(Up) X(Right) X(Down) X(Insert) X(Delete) X(Zero) X(One) X(Two) X(Three) X(Four) X(Five) X(Six) X(Seven) X(Eight) X(Nine) X(A) X(B) X(C) X(D)     \
	X(E) X(F) X(G) X(H) X(I) X(J) X(K) X(L) X(M) X(N) X(O) X(P) X(Q) X(R) X(S) X(T) X(U) X(V) X(W) X(X_) X(Y) X(Z) X(F1) X(F2) X(F3) X(F4) X(F5) X(F6)         \
	X(F7) X(F8) X(F9) X(F10) X(F11) X(F12) X(LeftShift) X(RightShift) X(LeftControl) X(RightControl) X(LeftAlt) X(RightAlt) X(LeftCommand) X(RightCommand)     \
	X(Semicolon) X(Equals) X(Comma) X(Underscore) X(Hyphen) X(Period) X(Slash) X(Tilde) X(LeftBracket) X(Backslash) X(RightBracket) X(Apostrophe) X(Add)       \
	X(Subtract) X(Multiply) X(Divide) X(Decimal) X(NumPadZero) X(NumPadOne) X(NumPadTwo) X(NumPadThree) X(NumPadFour) X(NumPadFive) X(NumPadSix) X(NumPadSeven) \
	X(NumPadEight) X(NumPadNine) X(Gamepad_FaceButton_Bottom) X(Gamepad_LeftX) X(Gamepad_LeftY)
struct EKeys
{
#define ONE_KEY(K) static const FKey K;
	THE_KEYS(ONE_KEY)
#undef ONE_KEY
	static const FKey& X();
	static const FKey Invalid;
	static void GetAllKeys(TArray<FKey>& O);
	static bool IsModifierKey(const FKey& K) { return K.IsModifierKey(); }
};
struct FModifierKeysState
{
	bool bShift = false, bCtrl = false, bAlt = false, bCmd = false;
	bool IsShiftDown() const { return bShift; }
	bool IsControlDown() const { return bCtrl; }
	bool IsAltDown() const { return bAlt; }
	bool IsCommandDown() const { return bCmd; }
	bool IsLeftShiftDown() const { return bShift; }
	template <class... X> FModifierKeysState(X...) {}
};
struct FInputEvent : FModifierKeysState
{
	bool bRepeat = false;
	bool IsRepeat() const { return bRepeat; }
	const FModifierKeysState& GetModifierKeys() const { return *this; }
	uint32 GetUserIndex() const { return 0; }
};
struct FKeyEvent : FInputEvent
{
	FKey Key;
	FKeyEvent() {}
	FKeyEvent(const FKey& K, const FModifierKeysState&, uint32 = 0, bool bRep = false, uint32 = 0, uint32 = 0) : Key(K) { bRepeat = bRep; }
	FKey GetKey() const { return Key; }
	uint32 GetCharacter() const { return 0; }
};
struct FCharacterEvent : FInputEvent
{
	TCHAR C = 0;
	TCHAR GetCharacter() const { return C; }
};
struct FFocusEvent
{
	int Cause = 0;
	int GetCause() const { return Cause; }
};
enum class EGestureEvent : uint8 { None, Scroll, Magnify, Swipe, Rotate, LongPress };
struct FPointerEvent : FInputEvent
{
	FSlateVec At, Was;
	TSet<FKey> Held;
	FKey Button;
	float Wheel = 0;
	FSlateVec Gesture;
	EGestureEvent Kind = EGestureEvent::None;
	FPointerEvent() {}
	FPointerEvent(uint32, const FSlateVec& A, const FSlateVec& B, const TSet<FKey>& H, const FKey& K, float W, const FModifierKeysState&) : At(A), Was(B), Held(H), Button(K), Wheel(W) {}
	FPointerEvent(uint32, uint32, const FSlateVec& A, const FSlateVec& B, const TSet<FKey>& H, const FKey& K, float W, const FModifierKeysState&) : At(A), Was(B), Held(H), Button(K), Wheel(W) {}
	FPointerEvent(const FSlateVec& A, const FSlateVec& B, EGestureEvent T, const FSlateVec& D, bool = false) : At(A), Was(B), Gesture(D), Kind(T) {}
	FPointerEvent(const FSlateVec& A, const FSlateVec& B, const TSet<FKey>& H, const FModifierKeysState&, EGestureEvent T, const FSlateVec& D, bool = false) : At(A), Was(B), Held(H), Gesture(D), Kind(T) {}
	FSlateVec GetScreenSpacePosition() const { return At; }
	FSlateVec GetLastScreenSpacePosition() const { return Was; }
	FSlateVec GetCursorDelta() const { return At - Was; }
	FKey GetEffectingButton() const { return Button; }
	float GetWheelDelta() const { return Wheel; }
	bool IsMouseButtonDown(const FKey& K) const { return Held.Contains(K); }
	const TSet<FKey>& GetPressedButtons() const { return Held; }
	EGestureEvent GetGestureType() const { return Kind; }
	FSlateVec GetGestureDelta() const { return Gesture; }
	bool IsDirectionInvertedFromDevice() const { return false; }
	bool IsTouchEvent() const { return false; }
	uint32 GetPointerIndex() const { return 0; }
};
class SWidget;
enum class EFocusCause : uint8 { Mouse, Navigation, SetDirectly, Cleared, OtherWidgetLostFocus, WindowActivate };
struct FReply
{
	bool bDid = false;
	TSharedPtr<SWidget> Catch;
	static FReply Handled() { FReply R; R.bDid = true; return R; }
	static FReply Unhandled() { return FReply(); }
	bool IsEventHandled() const { return bDid; }
	FReply& CaptureMouse(TSharedRef<SWidget> W) { Catch = W; return *this; }
	FReply& ReleaseMouseCapture() { return *this; }
	FReply& SetUserFocus(TSharedRef<SWidget>, EFocusCause = EFocusCause::SetDirectly, bool = false) { return *this; }
	FReply& ClearUserFocus(bool = false) { return *this; }
	template <class... X> FReply& DetectDrag(X&&...) { return *this; }
	FReply& UseHighPrecisionMouseMovement(TSharedRef<SWidget>) { return *this; }
	FReply& PreventThrottling() { return *this; }
	FReply& SetMousePos(const FIntPoint&) { return *this; }
};
namespace EMouseCursor
{
enum Type
{
	None,
	Default,
	TextEditBeam,
	ResizeLeftRight,
	ResizeUpDown,
	CardinalCross,
	Crosshairs,
	Hand,
	GrabHand,
	GrabHandClosed,
	SlashedCircle
};
}
struct FCursorReply
{
	bool bDid = false;
	EMouseCursor::Type C = EMouseCursor::Default;
	static FCursorReply Cursor(EMouseCursor::Type A) { FCursorReply R; R.bDid = true; R.C = A; return R; }
	static FCursorReply Unhandled() { return {}; }
	bool IsEventHandled() const { return bDid; }
	EMouseCursor::Type GetCursorType() const { return C; }
};
namespace EMouseButtons
{
enum Type
{
	Left,
	Middle,
	Right
};
}
