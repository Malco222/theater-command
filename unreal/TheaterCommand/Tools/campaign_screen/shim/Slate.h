// The stand-in for Slate, part two: widgets, how they lay themselves out, are drawn and are clicked.
// Written from what each widget is documented to do, so that the game's own screens (CampaignHUD.cpp and the
// layers on it) compile unchanged and stand where Unreal would put them.
#pragma once
#include "SlateBase.h"
#include <list>
#include <map>
#include <tuple>
#include <algorithm>
DECLARE_DELEGATE_RetVal(FReply, FOnClicked)
DECLARE_DELEGATE_RetVal_TwoParams(FReply, FPointerDelegate, const FGeometry&, const FPointerEvent&)
DECLARE_DELEGATE_OneParam(FOnUserScrolled, float)
struct EVisibility
{
	uint8 V;
	constexpr EVisibility(uint8 A = 0) : V(A) {}
	static const EVisibility Visible, Collapsed, Hidden, HitTestInvisible, SelfHitTestInvisible, All;
	bool operator==(const EVisibility& O) const { return V == O.V; }
	bool operator!=(const EVisibility& O) const { return V != O.V; }
	bool IsVisible() const { return V == 0 || V == 3 || V == 4; }
	bool AreChildrenHitTestVisible() const { return V == 0 || V == 4; }
	bool IsHitTestVisible() const { return V == 0; }
	/** Whether a widget of this kind is let through a panel's own filter. */
	bool Meets(const EVisibility& Filter) const { return Filter == All || (Filter.IsVisible() ? IsVisible() : *this == Filter); }
	FString ToString() const { return V == 0 ? TEXT("Visible") : V == 1 ? TEXT("Collapsed") : V == 2 ? TEXT("Hidden") : TEXT("HitTestInvisible"); }
};
inline constexpr EVisibility EVisibility::Visible{0}, EVisibility::Collapsed{1}, EVisibility::Hidden{2}, EVisibility::HitTestInvisible{3}, EVisibility::SelfHitTestInvisible{4}, EVisibility::All{9};
struct FOptionalSize
{
	float V = -1;
	FOptionalSize() {}
	FOptionalSize(float A) : V(A) {}
	bool IsSet() const { return V != -1; }
	float Get() const { return V; }
};
template <class T> struct TAttribute
{
	typedef TFunction<T()> FGet;
	T Value{};
	bool bSet = false;
	FGet Getter;
	TAttribute() {}
	TAttribute(const TAttribute&) = default;
	TAttribute(TAttribute&&) = default;
	TAttribute& operator=(const TAttribute&) = default;
	TAttribute& operator=(TAttribute&&) = default;
	template <class O>
		requires(std::is_convertible_v<O, T> && !std::is_same_v<std::decay_t<O>, TAttribute>)
	TAttribute(O&& V) : Value(std::forward<O>(V)), bSet(true)
	{
	}
	template <class F> static TAttribute CreateLambda(F&& f)
	{
		TAttribute A;
		A.Getter = [g = std::decay_t<F>(std::forward<F>(f))]() mutable -> T { return g(); };
		A.bSet = true;
		return A;
	}
	template <class F> static TAttribute Create(F&& f) { return CreateLambda(std::forward<F>(f)); }
	template <class U, class M> static TAttribute CreateSP(U* O, M m) { return CreateLambda([O, m]() { return (O->*m)(); }); }
	template <class U, class M> static TAttribute CreateRaw(U* O, M m) { return CreateLambda([O, m]() { return (O->*m)(); }); }
	template <class U, class M> static TAttribute CreateUObject(U* O, M m) { return CreateLambda([O, m]() { return (O->*m)(); }); }
	T Get() const { return Getter ? T(Getter()) : Value; }
	T Get(const T& D) const { return bSet ? Get() : D; }
	bool IsSet() const { return bSet; }
	bool IsBound() const { return bool(Getter); }
	template <class O> void Set(O&& V)
	{
		Value = T(std::forward<O>(V));
		Getter = nullptr;
		bSet = true;
	}
	template <class F> void BindLambda(F&& f) { *this = CreateLambda(std::forward<F>(f)); }
	template <class F> void Bind(F&& f) { *this = CreateLambda(std::forward<F>(f)); }
};
template <class T> struct TSlateAttribute
{
	TAttribute<T> A;
	T Get() const { return A.Get(); }
	bool IsBound(const SWidget&) const { return A.IsBound(); }
	void Set(const SWidget&, const T& V) { A.Set(V); }
	void Assign(const SWidget&, const TAttribute<T>& V) { A = V; }
	TSlateAttribute() {}
	TSlateAttribute(const TAttribute<T>& V) : A(V) {}
	TSlateAttribute& operator=(const TAttribute<T>& V) { A = V; return *this; }
};
struct FArrangedWidget
{
	TSharedPtr<SWidget> Kept;
	TSharedRef<SWidget>& Widget;
	FGeometry Geometry;
	FArrangedWidget();
	FArrangedWidget(const TSharedRef<SWidget>& W, const FGeometry& G) : Kept(W), Widget(reinterpret_cast<TSharedRef<SWidget>&>(Kept)), Geometry(G) {}
	FArrangedWidget(const FArrangedWidget& O) : Kept(O.Kept), Widget(reinterpret_cast<TSharedRef<SWidget>&>(Kept)), Geometry(O.Geometry) {}
	FArrangedWidget& operator=(const FArrangedWidget& O)
	{
		Kept = O.Kept;
		Geometry = O.Geometry;
		return *this;
	}
};
struct FArrangedChildren
{
	EVisibility Filter;
	TArray<FArrangedWidget> List;
	explicit FArrangedChildren(EVisibility F) : Filter(F) {}
	bool Accepts(EVisibility V) const { return V.Meets(Filter); }
	void AddWidget(const FArrangedWidget& W) { List.Add(W); }
	void AddWidget(EVisibility V, const FArrangedWidget& W)
	{
		if (Accepts(V)) List.Add(W);
	}
	int32 Num() const { return List.Num(); }
	FArrangedWidget& operator[](int32 I) { return List[I]; }
	const FArrangedWidget& operator[](int32 I) const { return List[I]; }
	const FArrangedWidget& Last() const { return List.Last(); }
	auto begin() const { return List.begin(); }
	auto end() const { return List.end(); }
	EVisibility GetFilter() const { return Filter; }
};
/** What a widget holds, in the order it draws them. */
struct FChildren
{
	virtual ~FChildren() {}
	virtual int32 Num() const = 0;
	virtual TSharedRef<SWidget> GetChildAt(int32 I) = 0;
	TSharedRef<const SWidget> GetChildAt(int32 I) const { return const_cast<FChildren*>(this)->GetChildAt(I); }
	template <class F> void ForEachWidget(F&& f)
	{
		for (int32 I = 0; I < Num(); ++I) f(GetChildAt(I).Get());
	}
	template <class F> void ForEachWidget(F&& f) const
	{
		for (int32 I = 0; I < Num(); ++I) f(const_cast<const SWidget&>(GetChildAt(I).Get()));
	}
};
struct FNoChildren : FChildren
{
	int32 Num() const override { return 0; }
	TSharedRef<SWidget> GetChildAt(int32) override;
	static FNoChildren NoChildrenInstance;
};
struct ISlateMetaData
{
	virtual ~ISlateMetaData() {}
	virtual bool IsOfTypeImpl(const FName&) const { return false; }
	static FName TypeId() { return FName(TEXT("ISlateMetaData")); }
};
#define SLATE_METADATA_TYPE(T, Base)                      \
	static const FName& GetTypeId()                       \
	{                                                     \
		static FName N(TEXT(#T));                         \
		return N;                                         \
	}                                                     \
	virtual bool IsOfTypeImpl(const FName& N) const override { return GetTypeId() == N || Base::IsOfTypeImpl(N); }
struct FTagMetaData : ISlateMetaData
{
	SLATE_METADATA_TYPE(FTagMetaData, ISlateMetaData)
	FName Tag;
	explicit FTagMetaData(const FName& T) : Tag(T) {}
};
struct FHittestGrid;
struct FPaintArgs
{
	double Time = 0;
	float Delta = 0;
	bool bTicks = true;
	const SWidget* Parent = nullptr;
	FPaintArgs WithNewParent(const SWidget* W) const
	{
		FPaintArgs A = *this;
		A.Parent = W;
		return A;
	}
	double GetCurrentTime() const { return Time; }
	float GetDeltaTime() const { return Delta; }
	template <class... X> FPaintArgs WithNewTime(X...) const { return *this; }
	int32 RecordHittestGeometry(const SWidget*, const FGeometry&, int32 = 0) const { return 0; }
};
enum class EInvalidateWidgetReason : uint8 { None = 0, Layout = 1, Paint = 2, Volatility = 4, ChildOrder = 8, RenderTransform = 16, Visibility = 32, AttributeRegistration = 64, Prepass = 128, LayoutAndVolatility = 5 };
ENUM_CLASS_FLAGS(EInvalidateWidgetReason)
enum class EInvalidateWidget : uint8 { None = 0, Layout = 1, Paint = 2, LayoutAndVolatility = 5 };
enum class EActiveTimerReturnType : uint8 { Stop, Continue };
struct FActiveTimerHandle
{
};
struct IToolTip
{
	virtual ~IToolTip() {}
	virtual bool IsEmpty() const = 0;
	virtual FText Words() const { return FText(); }
	virtual TSharedRef<SWidget> AsWidget();
};
struct FTipWords : IToolTip
{
	TAttribute<FText> T;
	explicit FTipWords(const TAttribute<FText>& A) : T(A) {}
	bool IsEmpty() const override { return T.Get().IsEmpty(); }
	FText Words() const override { return T.Get(); }
};
struct FPopupMethodReply
{
	static FPopupMethodReply Unhandled() { return {}; }
};
struct FNavigationEvent
{
};
struct FNavigationReply
{
	static FNavigationReply Escape() { return {}; }
	static FNavigationReply Stop() { return {}; }
};
struct FCaptureLostEvent
{
	int32 UserIndex = 0;
	int32 PointerIndex = 0;
};
class SWidget : public TSharedFromThis<SWidget>
{
public:
	SWidget() {}
	virtual ~SWidget() {}
	SWidget(const SWidget&) = delete;
	// --- layout ---
	void SlatePrepass() { SlatePrepass(LastScale); }
	float GetPrepassLayoutScaleMultiplier() const { return LastScale; }
	void SlatePrepass(float Scale);
	FSlateOut GetDesiredSize() const { return FSlateOut(Desired); }
	virtual FVector2D ComputeDesiredSize(float) const = 0;
	virtual float GetRelativeLayoutScale(int32, float) const { return 1; }
	virtual bool CustomPrepass(float) { return true; }
	void SetCanTick(bool b) { bTicks = b; }
	bool GetCanTick() const { return bTicks; }
	bool bHasRelativeLayoutScale = false, bHasCustomPrepass = false;
	void SetHasCustomPrepass(bool b) { bHasCustomPrepass = b; }
	bool NeedsPrepass() const { return bUnmeasured; }
	void ArrangeChildren(const FGeometry& G, FArrangedChildren& C, bool = false) const { OnArrangeChildren(G, C); }
	virtual void OnArrangeChildren(const FGeometry&, FArrangedChildren&) const {}
	virtual FChildren* GetChildren() = 0;
	virtual FChildren* GetAllChildren() { return GetChildren(); }
	// --- drawing ---
	int32 Paint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const = 0;
	virtual void Tick(const FGeometry&, const double, const float) {}
	bool ShouldBeEnabled(bool bParent) const { return bParent && IsEnabled(); }
	bool IsChildWidgetCulled(const FSlateRect& Cull, const FArrangedWidget& C) const;
	const FGeometry& GetTickSpaceGeometry() const { return Placed; }
	const FGeometry& GetPaintSpaceGeometry() const { return Placed; }
	const FGeometry& GetCachedGeometry() const { return Placed; }
	bool FindChildGeometries(const FGeometry& G, const TSet<TSharedRef<SWidget>>& Find, TMap<TSharedRef<SWidget>, FArrangedWidget>& Found) const;
	FGeometry FindChildGeometry(const FGeometry& G, TSharedRef<SWidget> W) const;
	// --- how it is shown ---
	EVisibility GetVisibility() const { return Vis.Get(); }
	void SetVisibility(const TAttribute<EVisibility>& V) { Vis = V; bUnmeasured = true; }
	bool IsEnabled() const { return Enabled.Get(); }
	void SetEnabled(const TAttribute<bool>& V) { Enabled = V; }
	void SetToolTipText(const TAttribute<FText>& T) { Tip = MakeShared<FTipWords>(T); }
	void SetToolTipText(const FText& T)
	{
		if (T.IsEmpty()) Tip = nullptr;
		else Tip = MakeShared<FTipWords>(TAttribute<FText>(T));
	}
	void SetToolTip(const TSharedPtr<IToolTip>& T) { Tip = T; }
	virtual TSharedPtr<IToolTip> GetToolTip() { return Tip; }
	void EnableToolTipForceField(bool) {}
	void SetCursor(const TAttribute<TOptional<EMouseCursor::Type>>&) {}
	void SetRenderOpacity(float A) { Opacity = A; }
	float GetRenderOpacity() const { return Opacity; }
	void SetRenderTransform(const TAttribute<TOptional<FSlateRenderTransform>>& T) { Turn = T; }
	void SetRenderTransformPivot(const TAttribute<FVector2D>& P) { Pivot = P; }
	TOptional<FSlateRenderTransform> GetRenderTransform() const { return Turn.Get(); }
	FVector2D GetRenderTransformPivot() const { return Pivot.Get(); }
	void SetClipping(EWidgetClipping C) { Clip = C; }
	EWidgetClipping GetClipping() const { return Clip; }
	void SetPixelSnapping(EWidgetPixelSnapping) {}
	void SetTag(const FName& T) { TagName = T; }
	FName GetTag() const { return TagName; }
	template <class R> void Invalidate(R) { bUnmeasured = true; }
	void ForceVolatile(bool) {}
	void MarkPrepassAsDirty() { bUnmeasured = true; }
	// --- what it is ---
	FName GetType() const { return Type; }
	FString GetTypeAsString() const { return Type.ToString(); }
	FString GetReadableLocation() const { return Made; }
	FString ToString() const { return Type.ToString(); }
	TSharedPtr<SWidget> GetParentWidget() const { return Parent ? Parent->AsShared().ToSharedPtr() : TSharedPtr<SWidget>(); }
	bool IsParentValid() const { return Parent != nullptr; }
	template <class M> TSharedPtr<M> GetMetaData() const
	{
		for (const TSharedRef<ISlateMetaData>& E : Meta)
			if (E->IsOfTypeImpl(M::GetTypeId())) return StaticCastSharedRef<M>(E);
		return nullptr;
	}
	template <class M> void AddMetadata(const TSharedRef<M>& D) { Meta.Add(D); }
	// --- the pointer and the keys ---
	virtual bool IsHovered() const { return bOver; }
	bool IsDirectlyHovered() const { return bOver; }
	virtual void SetHover(const TAttribute<bool>&) {}
	bool HasMouseCapture() const { return false; }
	bool HasKeyboardFocus() const { return false; }
	bool HasAnyUserFocus() const { return false; }
	virtual bool IsInteractable() const { return false; }
	virtual bool SupportsKeyboardFocus() const { return false; }
	virtual FReply OnFocusReceived(const FGeometry&, const FFocusEvent&) { return FReply::Unhandled(); }
	virtual void OnFocusLost(const FFocusEvent&) {}
	virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent&) { return FReply::Unhandled(); }
	virtual FReply OnKeyUp(const FGeometry&, const FKeyEvent&) { return FReply::Unhandled(); }
	virtual FReply OnKeyChar(const FGeometry&, const FCharacterEvent&) { return FReply::Unhandled(); }
	virtual FReply OnPreviewKeyDown(const FGeometry&, const FKeyEvent&) { return FReply::Unhandled(); }
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) { return Down ? Down(G, E) : FReply::Unhandled(); }
	virtual FReply OnPreviewMouseButtonDown(const FGeometry&, const FPointerEvent&) { return FReply::Unhandled(); }
	virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) { return Up ? Up(G, E) : FReply::Unhandled(); }
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) { return Move ? Move(G, E) : FReply::Unhandled(); }
	virtual void OnMouseEnter(const FGeometry&, const FPointerEvent&) { bOver = true; }
	virtual void OnMouseLeave(const FPointerEvent&) { bOver = false; }
	virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent&) { return FReply::Unhandled(); }
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& G, const FPointerEvent& E) { return Twice ? Twice(G, E) : FReply::Unhandled(); }
	virtual FReply OnTouchGesture(const FGeometry&, const FPointerEvent&) { return FReply::Unhandled(); }
	virtual FReply OnTouchStarted(const FGeometry&, const FPointerEvent&) { return FReply::Unhandled(); }
	virtual FReply OnTouchMoved(const FGeometry&, const FPointerEvent&) { return FReply::Unhandled(); }
	virtual FReply OnTouchEnded(const FGeometry&, const FPointerEvent&) { return FReply::Unhandled(); }
	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const { return FCursorReply::Unhandled(); }
	virtual void OnMouseCaptureLost(const FCaptureLostEvent&) {}
	virtual FNavigationReply OnNavigation(const FGeometry&, const FNavigationEvent&) { return {}; }
	template <class D> TSharedRef<FActiveTimerHandle> RegisterActiveTimer(float, D) { return MakeShared<FActiveTimerHandle>(); }
	void UnRegisterActiveTimer(const TSharedRef<FActiveTimerHandle>&) {}
	// --- the stand-in's own ---
	typedef TFunction<FReply(const FGeometry&, const FPointerEvent&)> FPress;
	FPress Down, Up, Move, Twice;
	mutable FGeometry Placed;
	mutable uint64 PaintedAt = 0;
	mutable FSlateRect PaintClip;
	mutable int32 PaintLayer = 0;
	mutable float PaintAlpha = 1;
	FSlateVec Desired;
	float LastScale = 1;
	bool bUnmeasured = true, bTicks = true, bOver = false;
	SWidget* Parent = nullptr;
	FName Type;
	FString Made;
	TAttribute<EVisibility> Vis = TAttribute<EVisibility>(EVisibility::Visible);
	TAttribute<bool> Enabled = TAttribute<bool>(true);
	TAttribute<TOptional<FSlateRenderTransform>> Turn;
	TAttribute<FVector2D> Pivot = TAttribute<FVector2D>(FVector2D(0.5, 0.5));
	float Opacity = 1;
	EWidgetClipping Clip = EWidgetClipping::Inherit;
	TSharedPtr<IToolTip> Tip;
	TArray<TSharedRef<ISlateMetaData>> Meta;
	FName TagName;
	void Adopt(const TSharedRef<SWidget>& C) { C->Parent = this; }
	/** A child laid at a place in this widget, with its own turn. */
	FArrangedWidget Lay(const FGeometry& G, const TSharedRef<SWidget>& C, const FSlateVec& At, const FSlateVec& Size, float Scale = 1) const;
};
inline void NameWidget(SWidget& W, const char* Name, const FString& Made)
{
	W.Type = FName(Name);
	W.Made = Made;
}
typedef FPointerDelegate FPointerEventHandler;
struct SNullWidget
{
	static TSharedRef<SWidget> NullWidget;
};
inline TSharedRef<SWidget> FNoChildren::GetChildAt(int32) { return SNullWidget::NullWidget; }
inline FArrangedWidget::FArrangedWidget() : Kept(SNullWidget::NullWidget), Widget(reinterpret_cast<TSharedRef<SWidget>&>(Kept)) {}
inline uint32 GetTypeHash(const TSharedRef<SWidget>& W) { return (uint32)(reinterpret_cast<size_t>(&W.Get()) >> 4); }
struct FArrangedWithin
{
	float Offset, Size;
};
/** Where a child stands along one line of a slot. */
FArrangedWithin AlignWithin(int Align, float Room, float Wanted, float Before, float After, bool bClamp = true);
/** One place in a panel. */
struct FSlotBase
{
	SWidget* Owner = nullptr;
	TSharedPtr<SWidget> W;
	TAttribute<FMargin> Pad;
	EHorizontalAlignment H = HAlign_Fill;
	EVerticalAlignment V = VAlign_Fill;
	enum { Auto, Fill } Rule = Fill;
	TAttribute<float> Share = TAttribute<float>(1.0f), Shrink, Most, Least;
	int32 Z = 0;
	bool bFillRest = false;
	TOptional<float> FillBelow;
	TAttribute<FVector2D> At = TAttribute<FVector2D>(FVector2D(0, 0)), Big = TAttribute<FVector2D>(FVector2D(1, 1));
	virtual ~FSlotBase() {}
	void Put(const TSharedRef<SWidget>& N)
	{
		W = N;
		if (Owner) Owner->Adopt(N);
		if (Owner) Owner->bUnmeasured = true;
	}
	const TSharedRef<SWidget> GetWidget() const { return W.IsValid() ? W.ToSharedRef() : SNullWidget::NullWidget; }
	void AttachWidget(const TSharedRef<SWidget>& N) { Put(N); }
	void DetachWidget() { W = nullptr; }
	FMargin GetPadding() const { return Pad.Get(); }
	void SetPadding(const TAttribute<FMargin>& P) { Pad = P; }
	void SetHorizontalAlignment(EHorizontalAlignment A) { H = A; }
	void SetVerticalAlignment(EVerticalAlignment A) { V = A; }
	void SetAutoWidth() { Rule = Auto; }
	void SetAutoHeight() { Rule = Auto; }
	void SetFillWidth(const TAttribute<float>& A) { Rule = Fill; Share = A; }
	void SetFillHeight(const TAttribute<float>& A) { Rule = Fill; Share = A; }
	void SetMaxWidth(const TAttribute<float>& A) { Most = A; }
	void SetMaxHeight(const TAttribute<float>& A) { Most = A; }
	void SetPosition(const TAttribute<FVector2D>& A) { At = A; }
	void SetSize(const TAttribute<FVector2D>& A) { Big = A; }
	void SetZOrder(int32 A) { Z = A; }
	int32 GetZOrder() const { return Z; }
	FSlotBase& operator[](const TSharedRef<SWidget>& N) { Put(N); return *this; }
};
/** What Slot() and AddSlot() hand out to be filled in: a hold on the slot itself. */
struct FSlotHold
{
	std::shared_ptr<FSlotBase> S;
	using R = FSlotHold;
	FSlotHold() : S(std::make_shared<FSlotBase>()) {}
	explicit FSlotHold(std::shared_ptr<FSlotBase> A) : S(A) {}
	R& Padding(const TAttribute<FMargin>& P) { S->Pad = P; return *this; }
	R& Padding(float A, float B) { return Padding(FMargin(A, B)); }
	R& Padding(float A, float B, float C, float D) { return Padding(FMargin(A, B, C, D)); }
	template <class F> R& Padding_Lambda(F&& f) { return Padding(TAttribute<FMargin>::CreateLambda(std::forward<F>(f))); }
	R& HAlign(EHorizontalAlignment A) { S->H = A; return *this; }
	R& VAlign(EVerticalAlignment A) { S->V = A; return *this; }
	R& AutoWidth() { S->Rule = FSlotBase::Auto; return *this; }
	R& AutoHeight() { S->Rule = FSlotBase::Auto; return *this; }
	R& AutoSize() { S->Rule = FSlotBase::Auto; return *this; }
	R& FillWidth(const TAttribute<float>& A) { S->Rule = FSlotBase::Fill; S->Share = A; return *this; }
	R& FillHeight(const TAttribute<float>& A) { S->Rule = FSlotBase::Fill; S->Share = A; return *this; }
	R& FillSize(const TAttribute<float>& A) { S->Rule = FSlotBase::Fill; S->Share = A; return *this; }
	R& MaxWidth(const TAttribute<float>& A) { S->Most = A; return *this; }
	R& MaxHeight(const TAttribute<float>& A) { S->Most = A; return *this; }
	R& MaxSize(const TAttribute<float>& A) { S->Most = A; return *this; }
	R& MinWidth(const TAttribute<float>& A) { S->Least = A; return *this; }
	R& MinHeight(const TAttribute<float>& A) { S->Least = A; return *this; }
	R& ZOrder(int32 A) { S->Z = A; return *this; }
	R& Position(const TAttribute<FVector2D>& A) { S->At = A; return *this; }
	R& Size(const TAttribute<FVector2D>& A) { S->Big = A; return *this; }
	template <class F> R& Position_Lambda(F&& f) { return Position(TAttribute<FVector2D>::CreateLambda(std::forward<F>(f))); }
	template <class F> R& Size_Lambda(F&& f) { return Size(TAttribute<FVector2D>::CreateLambda(std::forward<F>(f))); }
	R& FillEmptySpace(bool b) { S->bFillRest = b; return *this; }
	R& FillLineWhenSizeLessThan(TOptional<float> A) { S->FillBelow = A; return *this; }
	template <class P> R& Expose(P*& O) { O = static_cast<P*>(S.get()); return *this; }
	R& operator[](const TSharedRef<SWidget>& N) { S->Put(N); return *this; }
	FSlotBase* GetSlot() const { return S.get(); }
};
struct FPanelSlots : FChildren
{
	SWidget* Owner;
	std::vector<std::shared_ptr<FSlotBase>> L;
	explicit FPanelSlots(SWidget* O) : Owner(O) {}
	int32 Num() const override { return (int32)L.size(); }
	TSharedRef<SWidget> GetChildAt(int32 I) override { return L[I]->GetWidget(); }
	FSlotBase& operator[](int32 I) { return *L[I]; }
	const FSlotBase& operator[](int32 I) const { return *L[I]; }
	void Join(const std::shared_ptr<FSlotBase>& S, int32 At = -1)
	{
		S->Owner = Owner;
		if (S->W.IsValid()) Owner->Adopt(S->W.ToSharedRef());
		if (At < 0 || At > Num()) L.push_back(S);
		else L.insert(L.begin() + At, S);
		Owner->bUnmeasured = true;
	}
	void Empty()
	{
		L.clear();
		Owner->bUnmeasured = true;
	}
	int32 Remove(const TSharedRef<SWidget>& W)
	{
		for (size_t I = 0; I < L.size(); ++I)
			if (L[I]->W.Get() == &W.Get())
			{
				L.erase(L.begin() + I);
				Owner->bUnmeasured = true;
				return (int32)I;
			}
		return -1;
	}
};
// ---- how a widget is asked for ----
struct FNoContent
{
	TSharedRef<SWidget> Widget = SNullWidget::NullWidget;
};
template <class Self> struct TBaseArgs
{
	typedef Self WidgetArgsType;
	TAttribute<FText> TipWords;
	TSharedPtr<IToolTip> TipOwn;
	TAttribute<bool> bOn = TAttribute<bool>(true);
	TAttribute<EVisibility> Shown = TAttribute<EVisibility>(EVisibility::Visible);
	float Fade = 1;
	EWidgetClipping Cut = EWidgetClipping::Inherit;
	bool bCut = false;
	TAttribute<TOptional<FSlateRenderTransform>> Turned;
	TAttribute<FVector2D> Round = TAttribute<FVector2D>(FVector2D(0.5, 0.5));
	FName TagIs;
	TArray<TSharedRef<ISlateMetaData>> Datas;
	Self& Me() { return static_cast<Self&>(*this); }
	Self& ToolTipText(const TAttribute<FText>& T) { TipWords = T; return Me(); }
	template <class F> Self& ToolTipText_Lambda(F&& f) { return ToolTipText(TAttribute<FText>::CreateLambda(std::forward<F>(f))); }
	Self& ToolTip(const TSharedPtr<IToolTip>& T) { TipOwn = T; return Me(); }
	Self& IsEnabled(const TAttribute<bool>& A) { bOn = A; return Me(); }
	template <class F> Self& IsEnabled_Lambda(F&& f) { return IsEnabled(TAttribute<bool>::CreateLambda(std::forward<F>(f))); }
	template <class U, class M> Self& IsEnabled(U* O, M m) { return IsEnabled(TAttribute<bool>::CreateRaw(O, m)); }
	Self& Visibility(const TAttribute<EVisibility>& A) { Shown = A; return Me(); }
	template <class F> Self& Visibility_Lambda(F&& f) { return Visibility(TAttribute<EVisibility>::CreateLambda(std::forward<F>(f))); }
	template <class U, class M> Self& Visibility(U* O, M m) { return Visibility(TAttribute<EVisibility>::CreateRaw(O, m)); }
	Self& RenderOpacity(float A) { Fade = A; return Me(); }
	Self& Clipping(EWidgetClipping C) { Cut = C; bCut = true; return Me(); }
	Self& RenderTransform(const TAttribute<TOptional<FSlateRenderTransform>>& T) { Turned = T; return Me(); }
	Self& RenderTransform(const FSlateRenderTransform& T) { Turned = TOptional<FSlateRenderTransform>(T); return Me(); }
	template <class F> Self& RenderTransform_Lambda(F&& f) { return RenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda(std::forward<F>(f))); }
	Self& RenderTransformPivot(const TAttribute<FVector2D>& P) { Round = P; return Me(); }
	Self& Tag(const FName& T) { TagIs = T; return Me(); }
	Self& Cursor(EMouseCursor::Type) { return Me(); }
	Self& ForceVolatile(bool) { return Me(); }
	template <class M> Self& AddMetaData(const TSharedRef<M>& D) { Datas.Add(D); return Me(); }
	void Give(SWidget& W) const
	{
		if (TipOwn.IsValid()) W.SetToolTip(TipOwn);
		else if (TipWords.IsSet()) W.SetToolTipText(TipWords);
		W.Enabled = bOn;
		W.Vis = Shown;
		W.Opacity = Fade;
		if (bCut) W.Clip = Cut;
		W.Turn = Turned;
		W.Pivot = Round;
		W.TagName = TagIs;
		for (const TSharedRef<ISlateMetaData>& D : Datas) W.Meta.Add(D);
	}
};
#define SLATE_BEGIN_ARGS(T)                              \
public:                                                  \
	struct FArguments : public TBaseArgs<FArguments>     \
	{                                                    \
		typedef FArguments WidgetArgsType;               \
		typedef T WidgetType;                            \
		FArguments()
#define SLATE_END_ARGS() \
	}                    \
	;
#define SLATE_USER_ARGS(T) SLATE_BEGIN_ARGS(T)
#define SLATE_ATTRIBUTE(T, N)                                                                                                         \
	TAttribute<T> _##N;                                                                                                               \
	WidgetArgsType& N(TAttribute<T> A)                                                                                                \
	{                                                                                                                                 \
		_##N = std::move(A);                                                                                                          \
		return *this;                                                                                                                 \
	}                                                                                                                                 \
	template <class F_> WidgetArgsType& N##_Lambda(F_&& f_) { return N(TAttribute<T>::CreateLambda(std::forward<F_>(f_))); }          \
	template <class U_, class M_> WidgetArgsType& N(U_* o_, M_ m_) { return N(TAttribute<T>::CreateRaw(o_, m_)); }                    \
	template <class U_, class M_> WidgetArgsType& N##_Raw(U_* o_, M_ m_) { return N(TAttribute<T>::CreateRaw(o_, m_)); }              \
	template <class U_, class M_> WidgetArgsType& N##_UObject(U_* o_, M_ m_) { return N(TAttribute<T>::CreateRaw(o_, m_)); }          \
	template <class F_> WidgetArgsType& N##_Static(F_ f_) { return N(TAttribute<T>::CreateLambda(f_)); }
#define SLATE_ARGUMENT(T, N)                                   \
	T _##N;                                                    \
	WidgetArgsType& N(T A)                                     \
	{                                                          \
		_##N = std::move(A);                                   \
		return *this;                                          \
	}
#define SLATE_ARGUMENT_DEFAULT(T, N) SLATE_ARGUMENT(T, N)
#define SLATE_STYLE_ARGUMENT(T, N)                             \
	const T* _##N = nullptr;                                   \
	WidgetArgsType& N(const T* A)                              \
	{                                                          \
		_##N = A;                                              \
		return *this;                                          \
	}
#define SLATE_EVENT(D, N)                                                                                            \
	D _##N;                                                                                                          \
	WidgetArgsType& N(const D& A)                                                                                    \
	{                                                                                                                \
		_##N = A;                                                                                                    \
		return *this;                                                                                                \
	}                                                                                                                \
	template <class F_> WidgetArgsType& N##_Lambda(F_&& f_)                                                          \
	{                                                                                                                \
		_##N = D::CreateLambda(std::forward<F_>(f_));                                                                \
		return *this;                                                                                                \
	}                                                                                                                \
	template <class U_, class M_> WidgetArgsType& N(U_* o_, M_ m_)                                                   \
	{                                                                                                                \
		_##N = D::CreateRaw(o_, m_);                                                                                 \
		return *this;                                                                                                \
	}                                                                                                                \
	template <class U_, class M_> WidgetArgsType& N##_Raw(U_* o_, M_ m_) { return N(o_, m_); }                       \
	template <class U_, class M_> WidgetArgsType& N##_UObject(U_* o_, M_ m_) { return N(o_, m_); }
#define SLATE_NAMED_SLOT(A, N)                                 \
	FNoContent _##N;                                           \
	A& N(const TSharedRef<SWidget>& W)                         \
	{                                                          \
		_##N.Widget = W;                                       \
		return *this;                                          \
	}                                                          \
	struct F##N##Taker                                         \
	{                                                          \
		A& Of;                                                 \
		A& operator[](const TSharedRef<SWidget>& W) { return Of.N(W); } \
	};                                                         \
	F##N##Taker N() { return {*this}; }
#define SLATE_DEFAULT_SLOT(A, N) \
	SLATE_NAMED_SLOT(A, N)       \
	A& operator[](const TSharedRef<SWidget>& W) { return N(W); }
#define SLATE_SLOT_ARGUMENT(T, N)                                          \
	std::vector<std::shared_ptr<FSlotBase>> _##N;                          \
	WidgetArgsType& operator+(const FSlotHold& S)                          \
	{                                                                      \
		_##N.push_back(S.S);                                               \
		return *this;                                                      \
	}
#define SLATE_SUPPORTS_SLOT(T) SLATE_SLOT_ARGUMENT(T, Slots)
#define SLATE_DECLARE_WIDGET(T, P)
#define SLATE_IMPLEMENT_WIDGET(T)
/** (A widget may name something of its own "Type": what it's called goes in by its base.) */
template <class W, class... Q> struct TMake
{
	TSharedRef<W> It;
	std::tuple<Q...> Rest;
	TMake(const char* Name, const char* File, int Line, Q&&... q) : It(MakeShared<W>()), Rest(std::forward<Q>(q)...)
	{
		const char* Cut = strrchr(File, '/');
		NameWidget(It.Get(), Name, FString(Cut ? Cut + 1 : File) + FString::Printf(TEXT("(%d)"), Line));
	}
	TSharedRef<W> operator<<=(const typename W::FArguments& A) const
	{
		A.Give(It.Get());
		std::apply([&](const auto&... q) { const_cast<W&>(It.Get()).Construct(A, const_cast<std::remove_const_t<std::remove_reference_t<decltype(q)>>&>(q)...); }, Rest);
		return It;
	}
	template <class P> const TMake& Expose(P& Into) const
	{
		Into = It;
		return *this;
	}
};
template <class W, class... Q> TMake<W, Q...> MakeWidget(const char* N, const char* F, int L, Q&&... q) { return TMake<W, Q...>(N, F, L, std::forward<Q>(q)...); }
#define SNew(T, ...) MakeWidget<T>(#T, __FILE__, __LINE__ __VA_OPT__(, ) __VA_ARGS__) <<= T::FArguments()
#define SAssignNew(I, T, ...) MakeWidget<T>(#T, __FILE__, __LINE__ __VA_OPT__(, ) __VA_ARGS__).Expose(I) <<= T::FArguments()
#define SArgumentNew(A, T, ...) MakeWidget<T>(#T, __FILE__, __LINE__ __VA_OPT__(, ) __VA_ARGS__) <<= A
// ---- kinds of widget ----
class SLeafWidget : public SWidget
{
public:
	FNoChildren None;
	FChildren* GetChildren() override { return &None; }
};
class SPanel : public SWidget
{
public:
	int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	int32 PaintArrangedChildren(const FPaintArgs& Args, const FArrangedChildren& C, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const;
};
struct FCompoundSlot : FSlotBase, FChildren
{
	explicit FCompoundSlot(SWidget* O) { Owner = O; }
	int32 Num() const override { return W.IsValid() && W.Get() != &SNullWidget::NullWidget.Get() ? 1 : 0; }
	TSharedRef<SWidget> GetChildAt(int32) override { return FSlotBase::GetWidget(); }
	FCompoundSlot& operator[](const TSharedRef<SWidget>& N) { Put(N); return *this; }
	FCompoundSlot& Padding(const TAttribute<FMargin>& P) { Pad = P; return *this; }
	FCompoundSlot& Padding(float A, float B) { Pad = FMargin(A, B); return *this; }
	FCompoundSlot& HAlign(EHorizontalAlignment A) { H = A; return *this; }
	FCompoundSlot& VAlign(EVerticalAlignment A) { V = A; return *this; }
};
class SCompoundWidget : public SWidget
{
public:
	FCompoundSlot ChildSlot{this};
	TAttribute<FLinearColor> InkOver = TAttribute<FLinearColor>(FLinearColor(1, 1, 1, 1));
	TAttribute<FSlateColor> Foreground = TAttribute<FSlateColor>(FSlateColor::UseForeground());
	FChildren* GetChildren() override { return &ChildSlot; }
	FVector2D ComputeDesiredSize(float) const override;
	void OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const override;
	int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	void SetColorAndOpacity(const TAttribute<FLinearColor>& C) { InkOver = C; }
	void SetForegroundColor(const TAttribute<FSlateColor>& C) { Foreground = C; }
	FLinearColor GetColorAndOpacity() const { return InkOver.Get(); }
};
typedef SCompoundWidget SUserWidget;
#define THE_SLOTTED(Me)                                                                                                            \
	struct FSlot : FSlotBase                                                                                                       \
	{                                                                                                                              \
		typedef FSlotHold FSlotArguments;                                                                                          \
	};                                                                                                                             \
	typedef FSlotHold FScopedWidgetSlotArguments;                                                                                  \
	static FSlotHold Slot()                                                                                                        \
	{                                                                                                                              \
		return FSlotHold(std::make_shared<FSlot>());                                                                               \
	}                                                                                                                              \
	FPanelSlots Children{this};                                                                                                    \
	FChildren* GetChildren() override { return &Children; }                                                                        \
	void Take(const std::vector<std::shared_ptr<FSlotBase>>& L)                                                                    \
	{                                                                                                                              \
		for (const auto& S : L) Children.Join(S);                                                                                  \
	}                                                                                                                              \
	void ClearChildren() { Children.Empty(); }                                                                                     \
	int32 RemoveSlot(const TSharedRef<SWidget>& W) { return Children.Remove(W); }                                                  \
	int32 NumSlots() const { return Children.Num(); }                                                                              \
	bool IsValidSlotIndex(int32 I) const { return I >= 0 && I < Children.Num(); }                                                  \
	FSlot& GetSlot(int32 I) { return static_cast<FSlot&>(Children[I]); }
class SBoxPanel : public SPanel
{
public:
	explicit SBoxPanel(bool bAcross_) : bAcross(bAcross_) {}
	THE_SLOTTED(SBoxPanel)
	bool bAcross;
	FSlotHold AddSlot(int32 At = -1)
	{
		FSlotHold H = Slot();
		Children.Join(H.S, At);
		return H;
	}
	FSlotHold InsertSlot(int32 At = -1) { return AddSlot(At); }
	FVector2D ComputeDesiredSize(float) const override;
	void OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const override;
};
class SHorizontalBox : public SBoxPanel
{
public:
	SLATE_BEGIN_ARGS(SHorizontalBox) {}
		SLATE_SUPPORTS_SLOT(SHorizontalBox::FSlot)
	SLATE_END_ARGS()
	SHorizontalBox() : SBoxPanel(true) { bTicks = false; }
	void Construct(const FArguments& A) { Take(A._Slots); }
};
class SVerticalBox : public SBoxPanel
{
public:
	SLATE_BEGIN_ARGS(SVerticalBox) {}
		SLATE_SUPPORTS_SLOT(SVerticalBox::FSlot)
	SLATE_END_ARGS()
	SVerticalBox() : SBoxPanel(false) { bTicks = false; }
	void Construct(const FArguments& A) { Take(A._Slots); }
};
class SOverlay : public SPanel
{
public:
	SLATE_BEGIN_ARGS(SOverlay) {}
		SLATE_SUPPORTS_SLOT(SOverlay::FSlot)
	SLATE_END_ARGS()
	THE_SLOTTED(SOverlay)
	typedef FSlot FOverlaySlot;
	SOverlay() { bTicks = false; }
	void Construct(const FArguments& A)
	{
		Take(A._Slots);
		Sort();
	}
	void Sort()
	{
		std::stable_sort(Children.L.begin(), Children.L.end(), [](const auto& A, const auto& B) { return A->Z < B->Z; });
	}
	FSlotHold AddSlot(int32 Z = INDEX_NONE)
	{
		FSlotHold H = Slot();
		if (Z != INDEX_NONE) H.S->Z = Z;
		else H.S->Z = Children.Num() ? Children.L.back()->Z + 1 : 0;
		Children.Join(H.S);
		Sort();
		return H;
	}
	int32 GetNumWidgets() const { return Children.Num(); }
	FVector2D ComputeDesiredSize(float) const override;
	void OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const override;
	int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
};
class SCanvas : public SPanel
{
public:
	SLATE_BEGIN_ARGS(SCanvas) {}
		SLATE_SUPPORTS_SLOT(SCanvas::FSlot)
	SLATE_END_ARGS()
	THE_SLOTTED(SCanvas)
	void Construct(const FArguments& A) { Take(A._Slots); }
	FSlotHold AddSlot()
	{
		FSlotHold H = Slot();
		H.S->H = HAlign_Left;
		H.S->V = VAlign_Top;
		Children.Join(H.S);
		return H;
	}
	FVector2D ComputeDesiredSize(float) const override { return FVector2D(0, 0); }
	void OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const override;
};
class SWrapBox : public SPanel
{
public:
	SLATE_BEGIN_ARGS(SWrapBox) : _PreferredSize(100.0f), _InnerSlotPadding(FVector2D(0, 0)), _UseAllottedSize(false), _Orientation(Orient_Horizontal), _HAlign(HAlign_Left) {}
		SLATE_SLOT_ARGUMENT(SWrapBox::FSlot, Slots)
		SLATE_ATTRIBUTE(float, PreferredSize)
		SLATE_ATTRIBUTE(float, PreferredWidth)
		SLATE_ARGUMENT(FVector2D, InnerSlotPadding)
		SLATE_ARGUMENT(bool, UseAllottedSize)
		SLATE_ARGUMENT(bool, UseAllottedWidth)
		SLATE_ARGUMENT(EOrientation, Orientation)
		SLATE_ARGUMENT(EHorizontalAlignment, HAlign)
	SLATE_END_ARGS()
	THE_SLOTTED(SWrapBox)
	TAttribute<float> Wide;
	FVector2D Inner;
	bool bOwnWidth = false;
	EHorizontalAlignment HA = HAlign_Left;
	void Construct(const FArguments& A);
	FSlotHold AddSlot()
	{
		FSlotHold H = Slot();
		Children.Join(H.S);
		return H;
	}
	void SetWrapSize(const TAttribute<float>& W) { Wide = W; bUnmeasured = true; }
	void SetWrapWidth(const TAttribute<float>& W) { SetWrapSize(W); }
	void SetInnerSlotPadding(FVector2D P) { Inner = P; }
	struct FPlaced
	{
		const FSlotBase* S;
		FSlateVec At, Size;
	};
	std::vector<FPlaced> Place(float Width, FSlateVec& Whole) const;
	FVector2D ComputeDesiredSize(float) const override;
	void OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const override;
	void Tick(const FGeometry& G, const double, const float) override;
};
class SBox : public SPanel
{
public:
	SLATE_BEGIN_ARGS(SBox) : _HAlign(HAlign_Fill), _VAlign(VAlign_Fill), _Padding(FMargin(0)) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_ARGUMENT(EHorizontalAlignment, HAlign)
		SLATE_ARGUMENT(EVerticalAlignment, VAlign)
		SLATE_ATTRIBUTE(FMargin, Padding)
		SLATE_ATTRIBUTE(FOptionalSize, WidthOverride)
		SLATE_ATTRIBUTE(FOptionalSize, HeightOverride)
		SLATE_ATTRIBUTE(FOptionalSize, MinDesiredWidth)
		SLATE_ATTRIBUTE(FOptionalSize, MinDesiredHeight)
		SLATE_ATTRIBUTE(FOptionalSize, MaxDesiredWidth)
		SLATE_ATTRIBUTE(FOptionalSize, MaxDesiredHeight)
		SLATE_ATTRIBUTE(FOptionalSize, MinAspectRatio)
		SLATE_ATTRIBUTE(FOptionalSize, MaxAspectRatio)
	SLATE_END_ARGS()
	FCompoundSlot ChildSlot{this};
	TAttribute<FOptionalSize> W, H, MinW, MinH, MaxW, MaxH;
	SBox() { bTicks = false; }
	void Construct(const FArguments& A);
	FChildren* GetChildren() override { return &ChildSlot; }
	void SetContent(const TSharedRef<SWidget>& C) { ChildSlot[C]; }
	void SetWidthOverride(const TAttribute<FOptionalSize>& A) { W = A; bUnmeasured = true; }
	void SetHeightOverride(const TAttribute<FOptionalSize>& A) { H = A; bUnmeasured = true; }
	void SetMinDesiredWidth(const TAttribute<FOptionalSize>& A) { MinW = A; }
	void SetMinDesiredHeight(const TAttribute<FOptionalSize>& A) { MinH = A; }
	void SetMaxDesiredWidth(const TAttribute<FOptionalSize>& A) { MaxW = A; }
	void SetMaxDesiredHeight(const TAttribute<FOptionalSize>& A) { MaxH = A; }
	void SetPadding(const TAttribute<FMargin>& P) { ChildSlot.Pad = P; }
	void SetHAlign(EHorizontalAlignment A) { ChildSlot.H = A; }
	void SetVAlign(EVerticalAlignment A) { ChildSlot.V = A; }
	FVector2D ComputeDesiredSize(float) const override;
	void OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const override;
};
class SSpacer : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSpacer) : _Size(FVector2D(0, 0)) {}
		SLATE_ATTRIBUTE(FVector2D, Size)
	SLATE_END_ARGS()
	TAttribute<FVector2D> Big;
	void Construct(const FArguments& A)
	{
		Big = A._Size;
		bTicks = false;
		if (!A.Shown.IsBound() && A.Shown.Get() == EVisibility::Visible) Vis = EVisibility::SelfHitTestInvisible;
	}
	void SetSize(const TAttribute<FVector2D>& S) { Big = S; }
	FVector2D ComputeDesiredSize(float) const override { return Big.Get(); }
	int32 OnPaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&, int32 Layer, const FWidgetStyle&, bool) const override { return Layer; }
};
class SImage : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SImage) : _ColorAndOpacity(FSlateColor(FLinearColor(1, 1, 1, 1))), _FlipForRightToLeftFlowDirection(false) {}
		SLATE_ATTRIBUTE(const FSlateBrush*, Image)
		SLATE_ATTRIBUTE(FSlateColor, ColorAndOpacity)
		SLATE_ATTRIBUTE(TOptional<FVector2D>, DesiredSizeOverride)
		SLATE_ARGUMENT(bool, FlipForRightToLeftFlowDirection)
		SLATE_EVENT(FPointerDelegate, OnMouseButtonDown)
	SLATE_END_ARGS()
	TAttribute<const FSlateBrush*> Pic;
	TAttribute<FSlateColor> Ink;
	TAttribute<TOptional<FVector2D>> Big;
	void Construct(const FArguments& A);
	void SetImage(const TAttribute<const FSlateBrush*>& P) { Pic = P; }
	void SetColorAndOpacity(const TAttribute<FSlateColor>& C) { Ink = C; }
	void SetDesiredSizeOverride(const TAttribute<TOptional<FVector2D>>& S) { Big = S; }
	FVector2D ComputeDesiredSize(float) const override;
	int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
};
class SBorder : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBorder)
		: _HAlign(HAlign_Fill), _VAlign(VAlign_Fill), _Padding(FMargin(2.0f)), _ColorAndOpacity(FLinearColor(1, 1, 1, 1)), _BorderBackgroundColor(FSlateColor(FLinearColor(1, 1, 1, 1))), _ForegroundColor(FSlateColor::UseForeground()), _ShowEffectWhenDisabled(true)
	{
	}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_ARGUMENT(EHorizontalAlignment, HAlign)
		SLATE_ARGUMENT(EVerticalAlignment, VAlign)
		SLATE_ATTRIBUTE(FMargin, Padding)
		SLATE_EVENT(FPointerDelegate, OnMouseButtonDown)
		SLATE_EVENT(FPointerDelegate, OnMouseButtonUp)
		SLATE_EVENT(FPointerDelegate, OnMouseMove)
		SLATE_EVENT(FPointerDelegate, OnMouseDoubleClick)
		SLATE_ATTRIBUTE(const FSlateBrush*, BorderImage)
		SLATE_ATTRIBUTE(FVector2D, ContentScale)
		SLATE_ATTRIBUTE(FVector2D, DesiredSizeScale)
		SLATE_ATTRIBUTE(FLinearColor, ColorAndOpacity)
		SLATE_ATTRIBUTE(FSlateColor, BorderBackgroundColor)
		SLATE_ATTRIBUTE(FSlateColor, ForegroundColor)
		SLATE_ATTRIBUTE(bool, ShowEffectWhenDisabled)
	SLATE_END_ARGS()
	TAttribute<const FSlateBrush*> Image;
	TAttribute<FSlateColor> Behind;
	SBorder() { bTicks = false; }
	void Construct(const FArguments& A);
	void SetContent(const TSharedRef<SWidget>& C) { ChildSlot[C]; }
	const TSharedRef<SWidget> GetContent() const { return ChildSlot.GetWidget(); }
	void ClearContent() { ChildSlot.W = nullptr; }
	void SetBorderImage(const TAttribute<const FSlateBrush*>& I) { Image = I; }
	void SetBorderBackgroundColor(const TAttribute<FSlateColor>& C) { Behind = C; }
	void SetPadding(const TAttribute<FMargin>& P) { ChildSlot.Pad = P; }
	void SetHAlign(EHorizontalAlignment A) { ChildSlot.H = A; }
	void SetVAlign(EVerticalAlignment A) { ChildSlot.V = A; }
	void SetOnMouseButtonDown(const FPointerDelegate& D);
	int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
};
struct FSlateSound
{
	void SetResourceObject(UObject*) {}
};
struct FSlateWidgetStyle
{
	virtual ~FSlateWidgetStyle() {}
};
struct FButtonStyle : FSlateWidgetStyle
{
	typedef FButtonStyle Me;
	FSlateBrush Normal, Hovered, Pressed, Disabled;
	FMargin NormalPadding, PressedPadding;
	FSlateColor NormalForeground = FSlateColor::UseForeground(), HoveredForeground = NormalForeground, PressedForeground = NormalForeground, DisabledForeground = NormalForeground;
	FSlateSound PressedSlateSound, HoveredSlateSound;
	FButtonStyle() {}
	Me& SetNormal(const FSlateBrush& B) { Normal = B; return *this; }
	Me& SetHovered(const FSlateBrush& B) { Hovered = B; return *this; }
	Me& SetPressed(const FSlateBrush& B) { Pressed = B; return *this; }
	Me& SetDisabled(const FSlateBrush& B) { Disabled = B; return *this; }
	Me& SetNormalPadding(const FMargin& M) { NormalPadding = M; return *this; }
	Me& SetPressedPadding(const FMargin& M) { PressedPadding = M; return *this; }
	Me& SetNormalForeground(const FSlateColor& C) { NormalForeground = C; return *this; }
	Me& SetHoveredForeground(const FSlateColor& C) { HoveredForeground = C; return *this; }
	Me& SetPressedForeground(const FSlateColor& C) { PressedForeground = C; return *this; }
	Me& SetDisabledForeground(const FSlateColor& C) { DisabledForeground = C; return *this; }
	Me& SetPressedSound(const FSlateSound&) { return *this; }
	Me& SetHoveredSound(const FSlateSound&) { return *this; }
};
namespace EButtonClickMethod
{
enum Type
{
	DownAndUp,
	MouseDown,
	MouseUp,
	PreciseClick
};
}
namespace EButtonTouchMethod
{
enum Type
{
	DownAndUp,
	Down,
	PreciseTap
};
}
namespace EButtonPressMethod
{
enum Type
{
	DownAndUp,
	ButtonPress,
	ButtonRelease
};
}
class SButton : public SBorder
{
public:
	SLATE_BEGIN_ARGS(SButton)
		: _HAlign(HAlign_Fill), _VAlign(VAlign_Fill), _ContentPadding(FMargin(4.0f, 2.0f)), _ClickMethod(EButtonClickMethod::DownAndUp), _TouchMethod(EButtonTouchMethod::DownAndUp), _PressMethod(EButtonPressMethod::DownAndUp), _DesiredSizeScale(FVector2D(1, 1)),
		  _ContentScale(FVector2D(1, 1)), _ButtonColorAndOpacity(FSlateColor(FLinearColor(1, 1, 1, 1))), _ForegroundColor(FSlateColor::UseForeground()), _IsFocusable(true)
	{
	}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_STYLE_ARGUMENT(FButtonStyle, ButtonStyle)
		SLATE_STYLE_ARGUMENT(struct FTextBlockStyle, TextStyle)
		SLATE_ARGUMENT(EHorizontalAlignment, HAlign)
		SLATE_ARGUMENT(EVerticalAlignment, VAlign)
		SLATE_ATTRIBUTE(FMargin, ContentPadding)
		SLATE_ATTRIBUTE(FText, Text)
		SLATE_EVENT(FOnClicked, OnClicked)
		SLATE_EVENT(FSimpleDelegate, OnPressed)
		SLATE_EVENT(FSimpleDelegate, OnReleased)
		SLATE_EVENT(FSimpleDelegate, OnHovered)
		SLATE_EVENT(FSimpleDelegate, OnUnhovered)
		SLATE_ARGUMENT(EButtonClickMethod::Type, ClickMethod)
		SLATE_ARGUMENT(EButtonTouchMethod::Type, TouchMethod)
		SLATE_ARGUMENT(EButtonPressMethod::Type, PressMethod)
		SLATE_ATTRIBUTE(FVector2D, DesiredSizeScale)
		SLATE_ATTRIBUTE(FVector2D, ContentScale)
		SLATE_ATTRIBUTE(FSlateColor, ButtonColorAndOpacity)
		SLATE_ATTRIBUTE(FSlateColor, ForegroundColor)
		SLATE_ARGUMENT(bool, IsFocusable)
	SLATE_END_ARGS()
	const FButtonStyle* Style = nullptr;
	TAttribute<FMargin> Content;
	FOnClicked Click;
	FSimpleDelegate Hover, Unhover;
	bool bPress = false;
	SButton() { bTicks = false; }
	void Construct(const FArguments& A);
	bool IsPressed() const { return bPress; }
	bool IsInteractable() const override { return IsEnabled(); }
	void SimulateClick();
	void SetOnClicked(const FOnClicked& D) { Click = D; }
	void SetContentPadding(const TAttribute<FMargin>& P) { Content = P; }
	void SetButtonStyle(const FButtonStyle* S) { Style = S; }
	const FSlateBrush* GetBorder() const;
	FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override;
	FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override;
	FReply OnMouseButtonDoubleClick(const FGeometry& G, const FPointerEvent& E) override { return OnMouseButtonDown(G, E); }
	void OnMouseEnter(const FGeometry& G, const FPointerEvent& E) override;
	void OnMouseLeave(const FPointerEvent& E) override;
	int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
};
// ---- words ----
namespace ETextJustify
{
enum Type
{
	Left,
	Center,
	Right,
	InvariantLeft,
	InvariantRight
};
}
enum class ETextWrappingPolicy : uint8 { DefaultWrapping, AllowPerCharacterWrapping };
enum class ETextOverflowPolicy : uint8 { Clip, Ellipsis, MultilineEllipsis };
enum class ETextTransformPolicy : uint8 { None, ToLower, ToUpper };
struct FTextBlockStyle : FSlateWidgetStyle
{
	typedef FTextBlockStyle Me;
	FSlateFontInfo Font;
	FSlateColor ColorAndOpacity = FSlateColor(FLinearColor(1, 1, 1, 1));
	FVector2D ShadowOffset = FVector2D(0, 0);
	FLinearColor ShadowColorAndOpacity = FLinearColor(0, 0, 0, 1);
	Me& SetFont(const FSlateFontInfo& F) { Font = F; return *this; }
	Me& SetFontSize(float S) { Font.Size = S; return *this; }
	Me& SetColorAndOpacity(const FSlateColor& C) { ColorAndOpacity = C; return *this; }
	Me& SetShadowOffset(const FVector2D& O) { ShadowOffset = O; return *this; }
	Me& SetShadowColorAndOpacity(const FLinearColor& C) { ShadowColorAndOpacity = C; return *this; }
	Me& SetHighlightColor(const FSlateColor&) { return *this; }
	Me& SetUnderlineBrush(const FSlateBrush&) { return *this; }
	Me& SetTransformPolicy(ETextTransformPolicy) { return *this; }
	static const FTextBlockStyle& GetDefault();
};
/** Lines of words in one or more faces, broken to a width: what stands behind a text block and a rich text block. */
struct FWordPiece
{
	FString Words;
	FSlateFontInfo Font;
	FSlateColor Ink;
	bool bInk = true;
	FVector2D Shadow = FVector2D(0, 0);
	FLinearColor ShadowInk;
};
struct FLaidWord
{
	int32 Piece;
	FString Words;
	float X, W;
};
struct FLaidLine
{
	std::vector<FLaidWord> Words;
	float W = 0, H = 0, Y = 0;
};
struct FLaidText
{
	std::vector<FLaidLine> Lines;
	FSlateVec Size;
};
/** One letter's picture and measure. */
struct FGlyph
{
	float Advance = 0;
	int Left = 0, Top = 0, W = 0, H = 0;
	uint32 Index = 0;
	void* Face = nullptr;
	std::vector<uint8> Ink;
};
const FGlyph* GlyphOf(const FSlateFontInfo& I, float Scale, uint32 C);
float KernOf(const FSlateFontInfo& I, float Scale, const FGlyph* A, const FGlyph* B);
float SpacingOf(const FSlateFontInfo& I, float Scale);
int BaselineOf(const FSlateFontInfo& I, float Scale);
std::map<uint32, int>& MissingSigns();
FLaidText LayWords(const std::vector<FWordPiece>& Pieces, float WrapAt, float Scale, float LinePct, ETextWrappingPolicy How);
class STextBlock : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STextBlock) : _TextStyle(nullptr), _OverflowPolicy(ETextOverflowPolicy::Clip) {}
		SLATE_ATTRIBUTE(FText, Text)
		SLATE_STYLE_ARGUMENT(FTextBlockStyle, TextStyle)
		SLATE_ATTRIBUTE(FSlateFontInfo, Font)
		SLATE_ATTRIBUTE(FSlateColor, ColorAndOpacity)
		SLATE_ATTRIBUTE(FVector2D, ShadowOffset)
		SLATE_ATTRIBUTE(FLinearColor, ShadowColorAndOpacity)
		SLATE_ATTRIBUTE(FText, HighlightText)
		SLATE_ATTRIBUTE(float, WrapTextAt)
		SLATE_ATTRIBUTE(bool, AutoWrapText)
		SLATE_ATTRIBUTE(ETextWrappingPolicy, WrappingPolicy)
		SLATE_ATTRIBUTE(ETextTransformPolicy, TransformPolicy)
		SLATE_ATTRIBUTE(FMargin, Margin)
		SLATE_ATTRIBUTE(float, LineHeightPercentage)
		SLATE_ATTRIBUTE(ETextJustify::Type, Justification)
		SLATE_ATTRIBUTE(float, MinDesiredWidth)
		SLATE_ARGUMENT(TOptional<ETextOverflowPolicy>, OverflowPolicy)
	SLATE_END_ARGS()
	STextBlock() { bTicks = false; }
	void Construct(const FArguments& A);
	const FText& GetText() const
	{
		Said = Words.Get();
		return Said;
	}
	void SetText(const TAttribute<FText>& T) { Words = T; bUnmeasured = true; }
	void SetFont(const TAttribute<FSlateFontInfo>& F) { Face = F; bUnmeasured = true; }
	void SetColorAndOpacity(const TAttribute<FSlateColor>& C) { Ink = C; }
	void SetWrapTextAt(const TAttribute<float>& W) { WrapTextAt.A = W; bUnmeasured = true; }
	void SetAutoWrapText(const TAttribute<bool>& W) { AutoWrapText.A = W; bUnmeasured = true; }
	void SetJustification(const TAttribute<ETextJustify::Type>& J) { Just = J; }
	void SetShadowOffset(const TAttribute<FVector2D>& O) { Shadow = O; }
	void SetShadowColorAndOpacity(const TAttribute<FLinearColor>& O) { ShadowInk = O; }
	void SetMargin(const TAttribute<FMargin>& M) { Edge = M; }
	void SetOverflowPolicy(TOptional<ETextOverflowPolicy>) {}
	void SetMinDesiredWidth(const TAttribute<float>& M) { MinW = M; }
	FSlateFontInfo GetFont() const { return Face.IsSet() ? Face.Get() : Style.Font; }
	FVector2D ComputeDesiredSize(float Scale) const override;
	int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;

private:
	TSlateAttribute<bool> AutoWrapText;
	TSlateAttribute<float> WrapTextAt;

public:
	FTextBlockStyle Style;
	TAttribute<FText> Words;
	mutable FText Said;
	TAttribute<FSlateFontInfo> Face;
	TAttribute<FSlateColor> Ink;
	TAttribute<FVector2D> Shadow;
	TAttribute<FLinearColor> ShadowInk;
	TAttribute<FMargin> Edge;
	TAttribute<float> LinePct = TAttribute<float>(1.0f), MinW;
	TAttribute<ETextJustify::Type> Just = TAttribute<ETextJustify::Type>(ETextJustify::Left);
	TAttribute<ETextWrappingPolicy> How = TAttribute<ETextWrappingPolicy>(ETextWrappingPolicy::DefaultWrapping);
	mutable FSlateVec Stood; // (the size it was last drawn at: a line that folds by itself folds there)
	mutable FLaidText Laid;
	mutable float LaidScale = 0;
	float FoldAt() const;
	std::vector<FWordPiece> Pieces() const;
	friend struct FTextLook;
};
struct ISlateStyle
{
	virtual ~ISlateStyle() {}
	virtual const FSlateBrush* GetBrush(const FName& N, const ANSICHAR* = nullptr) const = 0;
	virtual const FSlateWidgetStyle* Find(const FName& N) const = 0;
	template <class T> const T& GetWidgetStyle(const FName& N, const ANSICHAR* = nullptr) const
	{
		const T* S = dynamic_cast<const T*>(Find(N));
		static T None;
		return S ? *S : None;
	}
	template <class T> bool HasWidgetStyle(const FName& N) const { return dynamic_cast<const T*>(Find(N)) != nullptr; }
	virtual FName GetStyleSetName() const { return FName(); }
};
struct FSlateStyleSet : ISlateStyle
{
	std::map<std::wstring, FSlateFontInfo> Letterings;
	void Set(const FName& N, const FSlateFontInfo& F) { Letterings[K(N)] = F; }
	FSlateFontInfo GetFontStyle(const FName& N) const { return Letterings.count(K(N)) ? Letterings.at(K(N)) : FSlateFontInfo(); }
	FName Own;
	std::map<std::wstring, std::shared_ptr<FSlateBrush>> Brushes;
	std::map<std::wstring, std::shared_ptr<FSlateWidgetStyle>> Styles;
	explicit FSlateStyleSet(const FName& N) : Own(N) {}
	static std::wstring K(const FName& N) { return std::wstring(*N.ToString().ToLower()); }
	void Set(const FName& N, FSlateBrush* B) { Brushes[K(N)].reset(B); }
	template <class T>
		requires std::is_base_of_v<FSlateWidgetStyle, T>
	void Set(const FName& N, const T& S)
	{
		Styles[K(N)] = std::make_shared<T>(S);
	}
	const FSlateBrush* GetBrush(const FName& N, const ANSICHAR* = nullptr) const override
	{
		auto I = Brushes.find(K(N));
		return I == Brushes.end() ? nullptr : I->second.get();
	}
	const FSlateWidgetStyle* Find(const FName& N) const override
	{
		auto I = Styles.find(K(N));
		return I == Styles.end() ? nullptr : I->second.get();
	}
	FName GetStyleSetName() const override { return Own; }
};
struct FCoreStyle
{
	static const ISlateStyle& Get();
	static FSlateFontInfo GetDefaultFontStyle(const FName& Face, float Size, const FFontOutlineSettings& = FFontOutlineSettings::NoOutline);
	static TSharedRef<const FCompositeFont> GetDefaultFont();
};
typedef FCoreStyle FAppStyle;
class SRichTextBlock : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SRichTextBlock) : _TextStyle(nullptr), _DecoratorStyleSet(nullptr) {}
		SLATE_ATTRIBUTE(FText, Text)
		SLATE_ATTRIBUTE(FText, HighlightText)
		SLATE_ATTRIBUTE(float, WrapTextAt)
		SLATE_ATTRIBUTE(bool, AutoWrapText)
		SLATE_ATTRIBUTE(ETextWrappingPolicy, WrappingPolicy)
		SLATE_ATTRIBUTE(FMargin, Margin)
		SLATE_ATTRIBUTE(float, LineHeightPercentage)
		SLATE_ATTRIBUTE(ETextJustify::Type, Justification)
		SLATE_STYLE_ARGUMENT(FTextBlockStyle, TextStyle)
		SLATE_ARGUMENT(const ISlateStyle*, DecoratorStyleSet)
	SLATE_END_ARGS()
	void Construct(const FArguments& A);
	void SetText(const TAttribute<FText>& T) { Words = T; }
	const FText GetText() const { return Words.Get(); }
	FVector2D ComputeDesiredSize(float Scale) const override;
	int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	TAttribute<FText> Words;
	TAttribute<float> WrapAt, LinePct;
	TAttribute<bool> bFolds;
	TAttribute<ETextJustify::Type> Just;
	FTextBlockStyle Style;
	const ISlateStyle* Set = nullptr;
	mutable FSlateVec Stood;
	float FoldAt() const;
	std::vector<FWordPiece> Pieces() const;
};
// ---- boxes that scale or scroll ----
namespace EStretch
{
enum Type
{
	None,
	Fill,
	ScaleToFit,
	ScaleToFitX,
	ScaleToFitY,
	ScaleToFill,
	ScaleBySafeZone,
	UserSpecified,
	UserSpecifiedWithClipping
};
}
namespace EStretchDirection
{
enum Type
{
	Both,
	DownOnly,
	UpOnly
};
}
class SScaleBox : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SScaleBox) : _HAlign(HAlign_Center), _VAlign(VAlign_Center), _StretchDirection(EStretchDirection::Both), _Stretch(EStretch::None), _UserSpecifiedScale(1.0f), _IgnoreInheritedScale(false) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_ARGUMENT(EHorizontalAlignment, HAlign)
		SLATE_ARGUMENT(EVerticalAlignment, VAlign)
		SLATE_ATTRIBUTE(EStretchDirection::Type, StretchDirection)
		SLATE_ATTRIBUTE(EStretch::Type, Stretch)
		SLATE_ATTRIBUTE(float, UserSpecifiedScale)
		SLATE_ATTRIBUTE(bool, IgnoreInheritedScale)
	SLATE_END_ARGS()
	SScaleBox()
	{
		bHasRelativeLayoutScale = true;
		bTicks = false;
	}
	void Construct(const FArguments& A);
	void SetContent(const TSharedRef<SWidget>& C) { ChildSlot[C]; }
	void SetUserSpecifiedScale(float A) { Own = A; }
	void SetStretch(EStretch::Type A) { How = A; }
	void SetStretchDirection(EStretchDirection::Type A) { Way = A; }
	TAttribute<EStretch::Type> How;
	TAttribute<EStretchDirection::Type> Way;
	TAttribute<float> Own;
	mutable TOptional<FVector2D> Area;
	mutable float Now = 1;
	float ScaleFor(const FSlateVec& Room, const FSlateVec& Wants) const;
	bool CustomPrepass(float) override;
	FVector2D ComputeDesiredSize(float) const override;
	float GetRelativeLayoutScale(int32, float) const override { return Now; }
	void OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const override;
	int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
};
class SDPIScaler : public SPanel
{
public:
	SLATE_BEGIN_ARGS(SDPIScaler) : _DPIScale(1.0f) {}
		SLATE_ATTRIBUTE(float, DPIScale)
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()
	SDPIScaler()
	{
		bHasRelativeLayoutScale = true;
		bTicks = false;
	}
	FCompoundSlot ChildSlot{this};
	TAttribute<float> By;
	void Construct(const FArguments& A)
	{
		By = A._DPIScale;
		ChildSlot[A._Content.Widget];
	}
	void SetContent(const TSharedRef<SWidget>& C) { ChildSlot[C]; }
	void SetDPIScale(const TAttribute<float>& S) { By = S; }
	FChildren* GetChildren() override { return &ChildSlot; }
	FVector2D ComputeDesiredSize(float) const override { return FVector2D(ChildSlot.GetWidget()->GetDesiredSize() * By.Get()); }
	float GetRelativeLayoutScale(int32, float) const override { return By.Get(); }
	void OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const override;
};
struct FScrollBarStyle : FSlateWidgetStyle
{
	FSlateBrush HorizontalBackgroundImage, VerticalBackgroundImage, VerticalTopSlotImage, HorizontalTopSlotImage, VerticalBottomSlotImage, HorizontalBottomSlotImage, NormalThumbImage, HoveredThumbImage, DraggedThumbImage;
	float Thickness = 9;
#define ONE_BRUSH(N) \
	FScrollBarStyle& Set##N(const FSlateBrush& B) { N = B; return *this; }
	ONE_BRUSH(HorizontalBackgroundImage) ONE_BRUSH(VerticalBackgroundImage) ONE_BRUSH(VerticalTopSlotImage) ONE_BRUSH(HorizontalTopSlotImage) ONE_BRUSH(VerticalBottomSlotImage) ONE_BRUSH(HorizontalBottomSlotImage) ONE_BRUSH(NormalThumbImage) ONE_BRUSH(HoveredThumbImage) ONE_BRUSH(DraggedThumbImage)
	FScrollBarStyle& SetThickness(float T) { Thickness = T; return *this; }
};
struct FScrollBoxStyle : FSlateWidgetStyle
{
	FSlateBrush TopShadowBrush, BottomShadowBrush, LeftShadowBrush, RightShadowBrush;
#undef ONE_BRUSH
};
enum class EDescendantScrollDestination : uint8 { IntoView, TopOrLeft, Center, BottomOrRight };
enum class EScrollWhenFocusChanges : uint8 { NoScroll, InstantScroll, AnimatedScroll };
enum class EConsumeMouseWheel : uint8 { WhenScrollingPossible, Always, Never };
enum class EAllowOverscroll : uint8 { Yes, No };
class SScrollBar : public SBorder
{
public:
	SLATE_BEGIN_ARGS(SScrollBar) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&) { bTicks = false; }
	bool bNeeded = false;
	float From = 0, Shows = 1;
	const FScrollBarStyle* Look = nullptr;
	FVector2D Thick = FVector2D(9, 9);
	bool bDown = true;
	bool IsNeeded() const { return bNeeded; }
	void SetState(float A, float B)
	{
		From = A;
		Shows = B;
		bNeeded = B < 0.9999f;
	}
	FVector2D ComputeDesiredSize(float) const override { return Thick; }
	int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
};
class SScrollPanel : public SPanel
{
public:
	SLATE_BEGIN_ARGS(SScrollPanel) {}
	SLATE_END_ARGS()
	FPanelSlots Children{this};
	bool bAcross = false;
	float Offset = 0;
	void Construct(const FArguments&) { Clip = EWidgetClipping::ClipToBounds; bTicks = false; }
	FChildren* GetChildren() override { return &Children; }
	FVector2D ComputeDesiredSize(float) const override;
	void OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const override;
};
class SScrollBox : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SScrollBox)
		: _Style(nullptr), _ScrollBarStyle(nullptr), _Orientation(Orient_Vertical), _ScrollBarVisibility(EVisibility::Visible), _ScrollBarAlwaysVisible(false), _ScrollBarThickness(FVector2D(9, 9)), _ScrollBarPadding(FMargin(2)), _ConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible),
		  _AllowOverscroll(EAllowOverscroll::Yes), _AnimateWheelScrolling(false), _WheelScrollMultiplier(1), _NavigationDestination(EDescendantScrollDestination::IntoView), _NavigationScrollPadding(0)
	{
	}
		SLATE_SLOT_ARGUMENT(SScrollBox::FSlot, Slots)
		SLATE_STYLE_ARGUMENT(FScrollBoxStyle, Style)
		SLATE_STYLE_ARGUMENT(FScrollBarStyle, ScrollBarStyle)
		SLATE_ARGUMENT(TSharedPtr<SScrollBar>, ExternalScrollbar)
		SLATE_ARGUMENT(EOrientation, Orientation)
		SLATE_ARGUMENT(EVisibility, ScrollBarVisibility)
		SLATE_ARGUMENT(bool, ScrollBarAlwaysVisible)
		SLATE_ARGUMENT(FVector2D, ScrollBarThickness)
		SLATE_ARGUMENT(FMargin, ScrollBarPadding)
		SLATE_ARGUMENT(EConsumeMouseWheel, ConsumeMouseWheel)
		SLATE_ARGUMENT(EAllowOverscroll, AllowOverscroll)
		SLATE_ARGUMENT(bool, AnimateWheelScrolling)
		SLATE_ARGUMENT(float, WheelScrollMultiplier)
		SLATE_ARGUMENT(EDescendantScrollDestination, NavigationDestination)
		SLATE_ARGUMENT(float, NavigationScrollPadding)
		SLATE_EVENT(FOnUserScrolled, OnUserScrolled)
	SLATE_END_ARGS()
	struct FSlot : FSlotBase
	{
		typedef FSlotHold FSlotArguments;
		FSlot() { Rule = Auto; }
	};
	typedef FSlotHold FScopedWidgetSlotArguments;
	static FSlotHold Slot() { return FSlotHold(std::make_shared<FSlot>()); }
	TSharedPtr<SScrollPanel> List;
	TSharedPtr<SScrollBar> Bar;
	bool bAcross = false;
	float Asked = 0;
	FOnUserScrolled Scrolled;
	TSharedPtr<SWidget> Bring;
	EDescendantScrollDestination BringTo = EDescendantScrollDestination::IntoView;
	EVisibility BarShown = EVisibility::Visible;
	void Construct(const FArguments& A);
	FSlotHold AddSlot(int32 At = -1)
	{
		FSlotHold H = Slot();
		List->Children.Join(H.S, At);
		bUnmeasured = true;
		return H;
	}
	void ClearChildren() { List->Children.Empty(); }
	void RemoveSlot(const TSharedRef<SWidget>& W) { List->Children.Remove(W); }
	float GetScrollOffset() const { return Asked; }
	float GetViewFraction() const { return Bar->Shows; }
	float GetScrollOffsetOfEnd() const;
	void SetScrollOffset(float O) { Asked = O; }
	void ScrollToStart() { Asked = 0; }
	void ScrollToEnd() { Asked = 1e9f; }
	void EndInertialScrolling() {}
	void ScrollDescendantIntoView(const TSharedPtr<SWidget>& W, bool = true, EDescendantScrollDestination To = EDescendantScrollDestination::IntoView, float = 0)
	{
		Bring = W;
		BringTo = To;
	}
	void Tick(const FGeometry& G, const double, const float) override;
	FReply OnMouseWheel(const FGeometry& G, const FPointerEvent& E) override;
};
// ---- the window ----
struct FWidgetAndPointer : FArrangedWidget
{
	using FArrangedWidget::FArrangedWidget;
	FWidgetAndPointer(const FArrangedWidget& A) : FArrangedWidget(A) {}
};
struct FHittestGrid
{
	class SWindow* Of = nullptr;
	TArray<FWidgetAndPointer> GetBubblePath(const FSlateVec& At, float, bool, int32 = 0) const;
};
class SWindow : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SWindow) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&) {}
	FHittestGrid Grid{this};
	const FHittestGrid& GetHittestGrid() const { return Grid; }
	FHittestGrid& GetHittestGrid() { return Grid; }
	FSlateVec Big;
	FSlateRect GetClientRectInScreen() const { return {0, 0, Big.X, Big.Y}; }
	FSlateRect GetRectInScreen() const { return {0, 0, Big.X, Big.Y}; }
	FSlateVec GetClientSizeInScreen() const { return Big; }
	FSlateVec GetSizeInScreen() const { return Big; }
	FSlateVec GetPositionInScreen() const { return {0, 0}; }
	float GetDPIScaleFactor() const { return PixelsAPoint; }
	float PixelsAPoint = 2;
	TSharedPtr<struct FGenericWindow> GetNativeWindow() const { return nullptr; }
	bool IsWindowMinimized() const { return false; }
	bool IsWindowMaximized() const { return false; }
	template <class... X> void Resize(X...) {}
	template <class... X> void ReshapeWindow(X...) {}
	template <class... X> void MoveWindowTo(X...) {}
	template <class... X> void SetSizeLimits(X...) {}
	void BringToFront(bool = false) {}
	void HACK_ForceToFront() {}
};
class SViewport : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SViewport) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&) {}
};
struct FWidgetPath
{
	FArrangedChildren Widgets{EVisibility::Visible};
	TSharedPtr<SWindow> TopLevelWindow;
	bool IsValid() const { return Widgets.Num() > 0; }
	TSharedRef<SWidget> GetLastWidget() const { return Widgets.Last().Widget; }
	TSharedRef<SWindow> GetWindow() const { return TopLevelWindow.ToSharedRef(); }
	bool ContainsWidget(const SWidget* W) const
	{
		for (const FArrangedWidget& E : Widgets)
			if (&E.Widget.Get() == W) return true;
		return false;
	}
	bool ContainsWidget(const TSharedRef<const SWidget>& W) const { return ContainsWidget(&W.Get()); }
	TSharedPtr<SWidget> Kept() const { return Widgets.Num() ? Widgets.Last().Kept : TSharedPtr<SWidget>(); }
};
typedef FWidgetPath FWeakWidgetPath;
class FSlateApplication;
struct IInputProcessor
{
	virtual ~IInputProcessor() {}
	virtual void Tick(const float, FSlateApplication&, TSharedRef<struct ICursor>) = 0;
	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent&) { return false; }
	virtual bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent&) { return false; }
	virtual bool HandleMouseMoveEvent(FSlateApplication&, const FPointerEvent&) { return false; }
	virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&) { return false; }
	virtual bool HandleMouseButtonUpEvent(FSlateApplication&, const FPointerEvent&) { return false; }
	virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication&, const FPointerEvent&) { return false; }
	virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication&, const FPointerEvent&, const FPointerEvent*) { return false; }
	virtual bool HandleAnalogInputEvent(FSlateApplication&, const struct FAnalogInputEvent&) { return false; }
	virtual const TCHAR* GetDebugName() const { return TEXT(""); }
};
struct FAnalogInputEvent : FKeyEvent
{
};
struct ICursor
{
	virtual ~ICursor() {}
	FVector2D At;
	FVector2D GetPosition() const { return At; }
	void SetPosition(int32 X, int32 Y) { At = FVector2D(X, Y); }
	void Show(bool) {}
	void SetType(EMouseCursor::Type) {}
};
class FSlateApplication
{
public:
	static FSlateApplication& Get();
	static bool IsInitialized() { return true; }
	FSlateRenderer Drawer;
	FSlateRenderer* GetRenderer() { return &Drawer; }
	FSlateVec Pointer = {-1000, -1000};
	TSet<FKey> Held;
	TArray<TSharedRef<SWindow>> Windows;
	TArray<TSharedPtr<IInputProcessor>> Before;
	TSharedPtr<SWidget> Caught;
	TSharedRef<ICursor> Mouse = MakeShared<ICursor>();
	const TSet<FKey>& GetPressedMouseButtons() const { return Held; }
	FModifierKeysState GetModifierKeys() const { return FModifierKeysState(); }
	double GetCurrentTime() const { return GClock; }
	float GetDeltaTime() const { return (float)GStep; }
	double GetLastUserInteractionTime() const { return GClock; }
	bool IsActive() const { return true; }
	FSlateVec GetCursorPos() const { return Pointer; }
	FSlateVec GetLastCursorPos() const { return Pointer; }
	void SetCursorPos(const FVector2D& P) { Pointer = P; }
	const TArray<TSharedRef<SWindow>>& GetInteractiveTopLevelWindows() const { return Windows; }
	const TArray<TSharedRef<SWindow>>& GetTopLevelWindows() const { return Windows; }
	TSharedPtr<SWindow> GetActiveTopLevelWindow() const { return Windows.Num() ? Windows[0].ToSharedPtr() : TSharedPtr<SWindow>(); }
	TSharedPtr<ICursor> GetPlatformCursor() const { return Mouse; }
	FWidgetPath LocateWindowUnderMouse(const FSlateVec& At, const TArray<TSharedRef<SWindow>>& In, bool bIgnoreEnabled = false, int32 = 0) const;
	bool RegisterInputPreProcessor(const TSharedPtr<IInputProcessor>& P, int32 = -1)
	{
		Before.Add(P);
		return true;
	}
	void UnregisterInputPreProcessor(const TSharedPtr<IInputProcessor>& P) { Before.Remove(P); }
	bool ProcessKeyDownEvent(const FKeyEvent& E);
	bool ProcessKeyUpEvent(const FKeyEvent& E);
	bool ProcessMouseMoveEvent(const FPointerEvent& E, bool = false);
	bool ProcessMouseButtonDownEvent(const TSharedPtr<struct FGenericWindow>&, const FPointerEvent& E);
	/** The second half of a doubled click: a button takes it as a press, a border only where it says so (OnMouseDoubleClick), and what nothing takes goes on to the game as a press. */
	bool ProcessMouseButtonDoubleClickEvent(const TSharedPtr<struct FGenericWindow>&, const FPointerEvent& E);
	bool ProcessMouseButtonUpEvent(const FPointerEvent& E);
	bool ProcessMouseWheelOrGestureEvent(const FPointerEvent& E, const FPointerEvent*);
	void ReleaseAllPointerCapture() { Caught = nullptr; }
	void ReleaseMouseCapture() { Caught = nullptr; }
	template <class... X> void SetAllUserFocus(X&&...) {}
	template <class... X> void SetUserFocus(X&&...) {}
	template <class... X> void SetKeyboardFocus(X&&...) {}
	template <class... X> void ClearKeyboardFocus(X&&...) {}
	void SetAllUserFocusToGameViewport(EFocusCause = EFocusCause::SetDirectly) {}
	void SetUserFocusToGameViewport(uint32, EFocusCause = EFocusCause::SetDirectly) {}
	TSharedPtr<SWidget> GetKeyboardFocusedWidget() const { return nullptr; }
	TSharedPtr<SWidget> GetUserFocusedWidget(uint32) const { return nullptr; }
	void PlaySound(const FSlateSound&, int32 = 0) const {}
	void Tick() {}
	void PumpMessages() {}
	void InvalidateAllWidgets(bool) {}
	bool IsMouseAttached() const { return true; }
	bool AnyMenusVisible() const { return false; }
	float GetApplicationScale() const { return 1; }
	TSharedPtr<SWidget> GetMouseCaptureWindow() const { return Caught; }
	bool HasAnyMouseCaptor() const { return Caught.IsValid(); }
	TFunction<bool(const FKey&, bool)> OnGameKey; // (a key no widget took goes on to the game)
	TArray<TWeakPtr<SWidget>> Over;
};
