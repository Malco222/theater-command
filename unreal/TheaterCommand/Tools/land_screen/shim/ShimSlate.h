#pragma once

// Slate's part of the stand-in (CoreMinimal.h beside it): fonts are measured by the letters' own widths (the font files'
// advances, written out by Tools/land_screen/widths.py), rounded up to whole pixels as the Mac draws them; what is drawn
// goes into a list, which Tools/land_screen/picture.py paints.

#include "CoreMinimal.h"

struct FSlateRect
{
	float Left = 0.0f, Top = 0.0f, Right = 0.0f, Bottom = 0.0f;
	FSlateRect() = default;
	FSlateRect(float L, float T, float R, float B) : Left(L), Top(T), Right(R), Bottom(B) {}
	bool ContainsPoint(const FVector2D& P) const { return P.X >= Left && P.X <= Right && P.Y >= Top && P.Y <= Bottom; }
	static bool DoRectanglesIntersect(const FSlateRect& A, const FSlateRect& B) { return !(B.Left > A.Right || A.Left > B.Right || B.Top > A.Bottom || A.Top > B.Bottom); }
};
struct FSlateLayoutTransform
{
	FVector2D By;
	float Scale = 1.0f;
	FSlateLayoutTransform() = default;
	explicit FSlateLayoutTransform(const FVector2D& To) : By(To) {}
	float GetScale() const { return Scale; }
};
struct FPaintGeometry { double X = 0.0, Y = 0.0, W = 0.0, H = 0.0; };
struct FGeometry
{
	FVector2D Size;
	float Scale = 2.0f;
	FVector2D GetLocalSize() const { return Size; }
	FVector2D GetAbsoluteSize() const { return Size * static_cast<double>(Scale); }
	FSlateLayoutTransform GetAccumulatedLayoutTransform() const { FSlateLayoutTransform T; T.Scale = Scale; return T; }
	FPaintGeometry ToPaintGeometry() const { return { 0.0, 0.0, Size.X, Size.Y }; }
	FPaintGeometry ToPaintGeometry(const FVector2D& Of, const FSlateLayoutTransform& At) const { return { At.By.X, At.By.Y, Of.X, Of.Y }; }
	FVector2D AbsoluteToLocal(const FVector2D& P) const { return P / static_cast<double>(Scale); }
	FVector2D LocalToAbsolute(const FVector2D& P) const { return P * static_cast<double>(Scale); }
	FVector2D GetAbsolutePosition() const { return FVector2D(); }
};

enum class EFontHinting { Default };
enum class EFontLoadingPolicy { LazyLoad };
struct FFontData { FString File; FFontData() = default; FFontData(const FString& Of, EFontHinting, EFontLoadingPolicy) : File(Of) {} };
struct FTypefaceEntry { FName Name; FFontData Font; FTypefaceEntry() = default; explicit FTypefaceEntry(const FName& Of) : Name(Of) {} };
struct FTypeface { TArray<FTypefaceEntry> Fonts; };
struct FCompositeFallbackFont { FTypeface Typeface; };
struct FStandaloneCompositeFont { FTypeface DefaultTypeface; FCompositeFallbackFont FallbackTypeface; };
struct FSlateFontInfo
{
	TSharedPtr<FStandaloneCompositeFont> Face;
	float Size = 10.0f;
	FName Weight;
	int32 LetterSpacing = 0;
	FSlateFontInfo() = default;
	FSlateFontInfo(TSharedPtr<FStandaloneCompositeFont> InFace, float InSize, const FName& InWeight) : Face(InFace), Size(InSize), Weight(InWeight) {}
	/** The font file's name without its folder ("PTSerif-Bold.ttf"). */
	std::string File() const
	{
		if (Face.IsValid())
		{
			for (const FTypefaceEntry& E : Face->DefaultTypeface.Fonts)
			{
				if (E.Name == Weight)
				{
					const std::string Whole = ShimNarrow(E.Font.File.S);
					return Whole.substr(Whole.find_last_of('/') + 1);
				}
			}
		}
		return "CourierPrime-Regular.ttf";
	}
};
struct FCoreStyle { static FSlateFontInfo GetDefaultFontStyle(const TCHAR*, float Size) { FSlateFontInfo F; F.Size = Size; return F; } };

class FSlateFontMeasure
{
public:
	/** Advances by font file and letter, in the em (widths.py's table). */
	static std::map<std::string, std::map<std::uint32_t, double>> Advances;
	static bool Load(const char* File);
	FVector2D Measure(const FString& Words, const FSlateFontInfo& Font, float Scale = 1.0f) const;
};
class FSlateRenderer { public: TSharedRef<FSlateFontMeasure> GetFontMeasureService() const { static TSharedRef<FSlateFontMeasure> One = MakeShared<FSlateFontMeasure>(); return One; } };
struct FModifierKeysState { bool bShift = false; bool IsShiftDown() const { return bShift; } bool IsAltDown() const { return false; } bool IsControlDown() const { return false; } bool IsCommandDown() const { return false; } };
class FSlateApplication
{
public:
	static FSlateApplication& Get() { static FSlateApplication One; return One; }
	static bool IsInitialized() { return true; }
	FSlateRenderer* GetRenderer() { return &Renderer; }
	FModifierKeysState GetModifierKeys() const { return Keys; }
	double GetCurrentTime() const { return FPlatformTime::Now; }
	FModifierKeysState Keys;
private:
	FSlateRenderer Renderer;
};

namespace ESlateBrushDrawType { enum Type { NoDrawType, Box, Border, Image, RoundedBox }; }
struct FSlateBrush
{
	UObject* Resource = nullptr;
	FVector2D ImageSize;
	ESlateBrushDrawType::Type DrawAs = ESlateBrushDrawType::Image;
	void SetResourceObject(UObject* Of) { Resource = Of; }
	UObject* GetResourceObject() const { return Resource; }
};
struct FSlateColorBrush : FSlateBrush { explicit FSlateColorBrush(const FLinearColor&) {} };
enum class ESlateDrawEffect : uint8 { None, IgnoreTextureAlpha };

struct FSlateWindowElementList
{
	struct FOne
	{
		int32 Layer = 0;
		char Kind = 'b';
		FPaintGeometry At;
		FLinearColor Ink;
		std::string Words, Font, Picture;
		float Size = 0.0f, Thick = 1.0f;
		int32 Spacing = 0;
		TArray<FVector2D> Points;
	};
	std::vector<FOne> All;
};
struct FSlateDrawElement
{
	static void MakeBox(FSlateWindowElementList& Out, int32 Layer, const FPaintGeometry& At, const FSlateBrush* Brush, ESlateDrawEffect, const FLinearColor& Ink)
	{
		FSlateWindowElementList::FOne One;
		One.Layer = Layer;
		One.At = At;
		One.Ink = Ink;
		if (const UTexture2D* Cloth = dynamic_cast<const UTexture2D*>(Brush->Resource)) One.Picture = Cloth->Name;
		Out.All.push_back(One);
	}
	static void MakeText(FSlateWindowElementList& Out, int32 Layer, const FPaintGeometry& At, const FString& Words, const FSlateFontInfo& Font, ESlateDrawEffect, const FLinearColor& Ink)
	{
		FSlateWindowElementList::FOne One;
		One.Layer = Layer;
		One.Kind = 't';
		One.At = At;
		One.Ink = Ink;
		One.Words = ShimNarrow(Words.S);
		One.Font = Font.File();
		One.Size = Font.Size;
		One.Spacing = Font.LetterSpacing;
		Out.All.push_back(One);
	}
	static void MakeLines(FSlateWindowElementList& Out, int32 Layer, const FPaintGeometry& At, const TArray<FVector2D>& Points, ESlateDrawEffect, const FLinearColor& Ink, bool, float Thick = 1.0f)
	{
		FSlateWindowElementList::FOne One;
		One.Layer = Layer;
		One.Kind = 'l';
		One.At = At;
		One.Ink = Ink;
		One.Points = Points;
		One.Thick = Thick;
		Out.All.push_back(One);
	}
};

struct FKey { int32 K = 0; bool bModifier = false; bool operator==(const FKey& O) const { return K == O.K; } bool operator!=(const FKey& O) const { return K != O.K; } bool IsModifierKey() const { return bModifier; } };
struct EKeys
{
#define SHIM_KEY(Name) inline static const FKey Name{ __COUNTER__ + 1 }
	SHIM_KEY(Invalid); SHIM_KEY(LeftMouseButton); SHIM_KEY(RightMouseButton); SHIM_KEY(MiddleMouseButton);
	SHIM_KEY(One); SHIM_KEY(Two); SHIM_KEY(Three); SHIM_KEY(Four); SHIM_KEY(Five); SHIM_KEY(Six); SHIM_KEY(Seven); SHIM_KEY(Eight); SHIM_KEY(Nine); SHIM_KEY(Zero);
	SHIM_KEY(A); SHIM_KEY(B); SHIM_KEY(C); SHIM_KEY(D); SHIM_KEY(E); SHIM_KEY(F); SHIM_KEY(G); SHIM_KEY(H); SHIM_KEY(I); SHIM_KEY(J); SHIM_KEY(K); SHIM_KEY(L); SHIM_KEY(M);
	SHIM_KEY(N); SHIM_KEY(O); SHIM_KEY(P); SHIM_KEY(Q); SHIM_KEY(R); SHIM_KEY(S); SHIM_KEY(T); SHIM_KEY(U); SHIM_KEY(V); SHIM_KEY(W); SHIM_KEY(X); SHIM_KEY(Y); SHIM_KEY(Z);
	SHIM_KEY(F1); SHIM_KEY(F2); SHIM_KEY(F3); SHIM_KEY(F4); SHIM_KEY(Up); SHIM_KEY(Down); SHIM_KEY(Left); SHIM_KEY(Right); SHIM_KEY(Enter); SHIM_KEY(Escape); SHIM_KEY(SpaceBar);
	SHIM_KEY(Tab); SHIM_KEY(Hyphen); SHIM_KEY(Equals); SHIM_KEY(Add); SHIM_KEY(Subtract); SHIM_KEY(Slash); SHIM_KEY(BackSpace);
	inline static const FKey LeftShift{ __COUNTER__ + 1, true };
#undef SHIM_KEY
};
enum class EFocusCause : uint8 { SetDirectly, Mouse };
class FReply
{
public:
	bool bTaken = false;
	static FReply Handled() { FReply R; R.bTaken = true; return R; }
	static FReply Unhandled() { return FReply(); }
	template <class T> FReply& CaptureMouse(const T&) { return *this; }
	template <class T> FReply& SetUserFocus(const T&, EFocusCause = EFocusCause::SetDirectly) { return *this; }
	FReply& ReleaseMouseCapture() { return *this; }
	bool IsEventHandled() const { return bTaken; }
};
struct EMouseCursor { enum Type { None, Default }; };
struct FCursorReply
{
	bool bNone = false;
	static FCursorReply Cursor(EMouseCursor::Type Of) { return { Of == EMouseCursor::None }; }
	static FCursorReply Unhandled() { return {}; }
};
enum class EGestureEvent : uint8 { None, Scroll, Magnify, Swipe, Rotate };
struct FInputEvent { bool bShift = false, bCtrl = false, bCmd = false, bAlt = false, bRepeat = false; bool IsShiftDown() const { return bShift; } bool IsControlDown() const { return bCtrl; } bool IsCommandDown() const { return bCmd; } bool IsAltDown() const { return bAlt; } bool IsRepeat() const { return bRepeat; } };
struct FKeyEvent : FInputEvent { FKey Key; FKey GetKey() const { return Key; } };
struct FPointerEvent : FInputEvent
{
	FVector2D At, Delta;
	FKey Button;
	float Wheel = 0.0f;
	EGestureEvent Gesture = EGestureEvent::None;
	FVector2D GetScreenSpacePosition() const { return At; }
	FVector2D GetCursorDelta() const { return Delta; }
	FVector2D GetGestureDelta() const { return Delta; }
	EGestureEvent GetGestureType() const { return Gesture; }
	bool IsDirectionInvertedFromDevice() const { return false; }
	FKey GetEffectingButton() const { return Button; }
	bool IsMouseButtonDown(const FKey& K) const { return Button == K; }
	float GetWheelDelta() const { return Wheel; }
};
struct FCaptureLostEvent {};
struct FFocusEvent {};
struct FPaintArgs {};
struct FWidgetStyle {};
enum class EVisibility : uint8 { Visible };

class SLeafWidget
{
public:
	virtual ~SLeafWidget() = default;
	void SetVisibility(EVisibility) {}
	bool HasMouseCapture() const { return false; }
	TSharedRef<SLeafWidget> SharedThis(SLeafWidget*) { return {}; }
	TSharedRef<SLeafWidget> AsShared() { return {}; }
	virtual FVector2D ComputeDesiredSize(float) const { return FVector2D(); }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&, int32, const FWidgetStyle&, bool) const { return 0; }
	virtual bool SupportsKeyboardFocus() const { return false; }
	virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent&) { return {}; }
	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) { return {}; }
	virtual FReply OnMouseMove(const FGeometry&, const FPointerEvent&) { return {}; }
	virtual void OnMouseCaptureLost(const FCaptureLostEvent&) {}
	virtual FReply OnMouseButtonDoubleClick(const FGeometry&, const FPointerEvent&) { return {}; }
	virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent&) { return {}; }
	virtual FReply OnTouchGesture(const FGeometry&, const FPointerEvent&) { return {}; }
	virtual void OnMouseLeave(const FPointerEvent&) {}
	virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent&) { return {}; }
	virtual FReply OnKeyUp(const FGeometry&, const FKeyEvent&) { return {}; }
	virtual void OnFocusLost(const FFocusEvent&) {}
	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const { return {}; }
	virtual void Tick(const FGeometry&, const double, const float) {}
};
#define SLATE_BEGIN_ARGS(Name) struct FArguments { using Self = FArguments; FArguments()
#define SLATE_ARGUMENT(Type, Name) Type _##Name{}; Self& Name(Type Of) { _##Name = Of; return *this; }
#define SLATE_END_ARGS() };
