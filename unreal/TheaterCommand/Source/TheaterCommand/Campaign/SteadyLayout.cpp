// Theater Command: an original WW2 strategy game. Personal, non-commercial.

#include "Campaign/SteadyLayout.h"

#include "CoreGlobals.h"
#include "HAL/PlatformTime.h"
#include "Layout/ArrangedChildren.h"
#include "Layout/ArrangedWidget.h"
#include "Layout/Geometry.h"
#include "Rendering/DrawElements.h"
#include "Types/PaintArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Types/ISlateMetaData.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "Widgets/Layout/SScrollBar.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/**
	 * Whether a line folds by itself, and whether its fold was set by hand, are kept private in Slate's text block, with
	 * no way to ask. The language lets an explicit instantiation name a private member (access is not checked there), so
	 * this asks it so: each tag below is handed a pointer to the one member it names, and nothing else is reached.
	 */
	struct FTextKinds : public STextBlock
	{
		using FWraps = TSlateAttribute<bool>;
		using FWrapAt = TSlateAttribute<float>;
	};

	template <typename TTag, typename TTag::FType TMember>
	struct TReach
	{
		friend typename TTag::FType Reach(TTag) { return TMember; }
	};

	struct FWrapsTag
	{
		using FType = FTextKinds::FWraps STextBlock::*;
		friend FType Reach(FWrapsTag);
	};

	struct FWrapAtTag
	{
		using FType = FTextKinds::FWrapAt STextBlock::*;
		friend FType Reach(FWrapAtTag);
	};

	template struct TReach<FWrapsTag, &STextBlock::AutoWrapText>;
	template struct TReach<FWrapAtTag, &STextBlock::WrapTextAt>;

	/** Marks a line or box this has taken up, and the width it was told while it waits to be drawn. */
	class FSteadyHeld : public ISlateMetaData
	{
	public:
		SLATE_METADATA_TYPE(FSteadyHeld, ISlateMetaData)

		float Told = 0.0f; // (0 once it folds at its own width)
	};

	const FName TextType(TEXT("STextBlock"));
	const FName WrapType(TEXT("SWrapBox"));
	const FName ScrollType(TEXT("SScrollBox"));
	const FName BarType(TEXT("SScrollBar"));
	const FName ScrollPanelType(TEXT("SScrollPanel"));

	TMap<const SWidget*, FVector2D> ScrollSizes; // (each scroll box in sight, and its measure when last looked at)

	/** A scroll box's own bar, among the few widgets that frame its list (not inside the list). */
	SScrollBar* BarOf(SWidget& Widget, int32 Depth)
	{
		SScrollBar* Bar = nullptr;
		if (FChildren* Children = Widget.GetChildren())
		{
			Children->ForEachWidget([&Bar, Depth](SWidget& Child)
			{
				if (Bar || Child.GetType() == ScrollPanelType)
				{
					return;
				}
				if (Child.GetType() == BarType)
				{
					Bar = static_cast<SScrollBar*>(&Child);
				}
				else if (Depth < 3)
				{
					Bar = BarOf(Child, Depth + 1);
				}
			});
		}
		return Bar;
	}

	// For the watch's note: how much is looked at, and how long it takes.
	int32 Calls = 0;
	int64 Looked = 0;
	int64 Told = 0;
	int32 Measured = 0;
	double Spent = 0.0;

	bool Drawn(const SWidget& Widget)
	{
		return Widget.GetTickSpaceGeometry().GetLocalSize().X > 1.0f;
	}

	/**
	 * Looks over Widget and all under it that is not put away (what is put away is taken up in the frame it comes back,
	 * before that frame is drawn). New lines and boxes not yet drawn are added to New; bMeasure is set where anything has
	 * not been measured since it was laid out.
	 */
	void Look(SWidget& Widget, bool& bMeasure, TArray<TSharedRef<SWidget>>& New, TArray<TSharedRef<SWidget>>& Scrolls)
	{
		++Looked;
		if (Widget.GetVisibility() == EVisibility::Collapsed)
		{
			return;
		}
		if (Widget.NeedsPrepass())
		{
			bMeasure = true;
		}
		const FName Type = Widget.GetType();
		if (Type == TextType)
		{
			STextBlock& Text = static_cast<STextBlock&>(Widget);
			if (const TSharedPtr<FSteadyHeld> Held = Text.GetMetaData<FSteadyHeld>())
			{
				if (Held->Told > 0.0f && Drawn(Text))
				{
					Text.SetWrapTextAt(0.0f); // (drawn now: from here it folds at its own width, as Slate folds it)
					Held->Told = 0.0f;
				}
			}
			else if ((Text.*Reach(FWrapsTag())).Get() && !(Text.*Reach(FWrapAtTag())).IsBound(Text) && (Text.*Reach(FWrapAtTag())).Get() <= 0.0f)
			{
				// A new line that folds by itself, its fold not set by hand (Folding's lines are set by hand).
				Text.AddMetadata(MakeShared<FSteadyHeld>());
				if (!Drawn(Text))
				{
					New.Add(Text.AsShared());
				}
			}
		}
		else if (Type == ScrollType)
		{
			Scrolls.Add(Widget.AsShared());
		}
		else if (Type == WrapType)
		{
			SWrapBox& Box = static_cast<SWrapBox&>(Widget);
			// (a box that folds at its own width ticks to learn it, UseAllottedSize; as it ticks only as it is drawn, its
			// first frame was measured at a hundred units)
			if (Box.GetCanTick() && !Box.GetMetaData<FSteadyHeld>())
			{
				Box.AddMetadata(MakeShared<FSteadyHeld>());
				if (!Drawn(Box))
				{
					New.Add(Box.AsShared());
				}
			}
		}
		if (FChildren* Children = Widget.GetChildren())
		{
			Children->ForEachWidget([&bMeasure, &New, &Scrolls](SWidget& Child)
			{
				Look(Child, bMeasure, New, Scrolls);
			});
		}
	}
}

namespace SteadyLayout
{
	bool Hold(SWidget& Root, float LayoutScale, TFunctionRef<void(const TSet<TSharedRef<SWidget>>&, TMap<TSharedRef<SWidget>, FArrangedWidget>&)> FindGeometries)
	{
		static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("TheaterSteadyOff")); // (for a test of the old way)
		if (bOff)
		{
			return false;
		}
		static const bool bNote = FParse::Param(FCommandLine::Get(), TEXT("TheaterLayoutWatch"));
		const double Began = bNote ? FPlatformTime::Seconds() : 0.0;
		bool bMeasure = false;
		TArray<TSharedRef<SWidget>> New;
		TArray<TSharedRef<SWidget>> Scrolls;
		Look(Root, bMeasure, New, Scrolls);
		bool bMeasured = bMeasure || New.Num() > 0;
		if (bMeasured)
		{
			Root.SlatePrepass(LayoutScale);
			++Measured;
		}
		// (Release 2, 11 December 2026.) A scroll box learns whether its list needs a scrollbar only as it is drawn, and
		// shows the bar the frame after: a list that grew past its box stood a bar's width (11 pixels) to the side for a
		// frame. Each scroll box newly in sight, or whose list was measured anew, is told now where it will be drawn.
		TArray<TSharedRef<SWidget>> Check;
		{
			TMap<const SWidget*, FVector2D> SizesNow;
			for (const TSharedRef<SWidget>& Scroll : Scrolls)
			{
				const FVector2D Size = Scroll->GetDesiredSize();
				const FVector2D* Was = ScrollSizes.Find(&Scroll.Get());
				if (bMeasured || !Was || !Was->Equals(Size, 0.5))
				{
					Check.Add(Scroll);
				}
				SizesNow.Add(&Scroll.Get(), Size);
			}
			ScrollSizes = MoveTemp(SizesNow);
		}
		// The new lines and boxes: laid out on paper as the frame will be drawn, each is told the width it will be drawn
		// at, and all is measured again. Three times at most, for a box whose width turns on a line beside it, or a list
		// narrowed by its new scrollbar.
		for (int32 Round = 0; Round < 3 && New.Num() + Check.Num() > 0; ++Round)
		{
			TSet<TSharedRef<SWidget>> Find(New);
			Find.Append(Check);
			TMap<TSharedRef<SWidget>, FArrangedWidget> Found;
			FindGeometries(Find, Found);
			bool bChanged = false;
			for (const TPair<TSharedRef<SWidget>, FArrangedWidget>& Each : Found)
			{
				const float Width = static_cast<float>(Each.Value.Geometry.GetLocalSize().X);
				SWidget& Widget = Each.Key.Get();
				if (Widget.GetType() == ScrollType)
				{
					// (as it ticks to be drawn, it sets its bar for the list it holds and the room it is given)
					SScrollBar* Bar = BarOf(Widget, 0);
					if (Bar && Width > 1.0f)
					{
						const bool bNeeded = Bar->IsNeeded();
						Widget.Tick(Each.Value.Geometry, FSlateApplication::Get().GetCurrentTime(), 0.0f);
						if (Bar->IsNeeded() != bNeeded)
						{
							bChanged = true;
						}
					}
					continue;
				}
				const TSharedPtr<FSteadyHeld> Held = Widget.GetMetaData<FSteadyHeld>();
				if (Width <= 1.0f || !Held.IsValid() || FMath::Abs(Held->Told - Width) <= 0.5f)
				{
					continue;
				}
				Held->Told = Width;
				if (Widget.GetType() == TextType)
				{
					static_cast<STextBlock&>(Widget).SetWrapTextAt(Width);
				}
				else
				{
					static_cast<SWrapBox&>(Widget).SetWrapSize(Width); // (its own tick sets the same as it is drawn)
				}
				bChanged = true;
				++Told;
			}
			if (!bChanged)
			{
				break;
			}
			Root.SlatePrepass(LayoutScale);
			bMeasured = true;
			++Measured;
		}
		if (bNote)
		{
			Spent += FPlatformTime::Seconds() - Began;
			if (++Calls % 600 == 0)
			{
				UE_LOG(LogTemp, Log, TEXT("Steady layout: %lld widgets looked at a frame; in the last 600 frames %lld lines and boxes told their width, the overlay measured again in %d frames; %.0f microseconds a frame."),
					Looked / 600, Told, Measured, Spent / 600.0 * 1.0e6);
				Looked = 0;
				Told = 0;
				Measured = 0;
				Spent = 0.0;
			}
		}
		return bMeasured;
	}
}

namespace
{
	TSet<const SWidget*> VeiledNow; // (drawn unseen in the last frame drawn)

	/** Whether a panel drawn in AllottedGeometry stands in sight at all: shown, and with some size. */
	bool HasRoom(const FGeometry& Geometry)
	{
		return Geometry.GetLocalSize().X > 1.0f && Geometry.GetLocalSize().Y > 1.0f;
	}

	FWidgetStyle Unseen(const FWidgetStyle& Style)
	{
		FWidgetStyle Out(Style);
		Out.BlendOpacity(0.0f);
		return Out;
	}
}

namespace SteadyLayout
{
	bool IsVeiled(const SWidget& Widget)
	{
		return VeiledNow.Contains(&Widget);
	}

	void BeginVeils()
	{
		VeiledNow.Reset();
	}

	void MarkVeiled(const SWidget& Widget)
	{
		VeiledNow.Add(&Widget);
	}
}

int32 SVeilOverlay::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	// (as SOverlay draws its slots, each over the last; a slot that has just come into sight is drawn unseen for its first frames)
	SteadyLayout::BeginVeils();
	static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("TheaterSteadyOff"));
	FArrangedChildren ArrangedChildren(EVisibility::Visible);
	ArrangeChildren(AllottedGeometry, ArrangedChildren);
	const uint64 Now = GFrameCounter;
	TMap<const SWidget*, uint64> ShownNow;
	int32 MaxLayerId = LayerId;
	const FPaintArgs NewArgs = Args.WithNewParent(this);
	const bool bChildrenEnabled = ShouldBeEnabled(bParentEnabled);
	for (int32 ChildIndex = 0; ChildIndex < ArrangedChildren.Num(); ++ChildIndex)
	{
		FArrangedWidget& Each = ArrangedChildren[ChildIndex];
		if (ChildIndex > 0)
		{
			MaxLayerId++;
		}
		const SWidget* Key = &Each.Widget.Get();
		uint64 Until = 0;
		if (HasRoom(Each.Geometry))
		{
			if (const uint64* Was = Shown.Find(Key))
			{
				Until = *Was;
			}
			else if (bStarted && !bOff)
			{
				Until = Now + SteadyLayout::VeilFrames; // (it has just come into sight)
			}
			ShownNow.Add(Key, Until);
		}
		const bool bVeiled = Now < Until;
		if (bVeiled)
		{
			SteadyLayout::MarkVeiled(Each.Widget.Get());
		}
		const int32 Drawn = Each.Widget->Paint(NewArgs, Each.Geometry, MyCullingRect, OutDrawElements, MaxLayerId, bVeiled ? Unseen(InWidgetStyle) : InWidgetStyle, bChildrenEnabled);
		const int32 OverlaySlotPadding = 10; // (as SOverlay: room for a slot's own layers)
		MaxLayerId = Drawn + FMath::Min(FMath::Max((Drawn - MaxLayerId) / OverlaySlotPadding, 1) * OverlaySlotPadding, 100);
	}
	Shown = MoveTemp(ShownNow);
	bStarted = true;
	return MaxLayerId;
}

void SVeil::Construct(const FArguments& InArgs)
{
	ChildSlot
	[
		InArgs._Content.Widget
	];
}

int32 SVeil::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("TheaterSteadyOff"));
	const uint64 Now = GFrameCounter;
	const bool bShown = ChildSlot.GetWidget()->GetVisibility().IsVisible() && HasRoom(AllottedGeometry);
	const bool bWas = bWasShown && LastDrawn + 1 >= Now; // (shown in the frame before, and drawn in it)
	if (bShown && !bWas && bStarted && !bOff)
	{
		Until = Now + SteadyLayout::VeilFrames;
	}
	bWasShown = bShown;
	LastDrawn = Now;
	bStarted = true;
	if (bShown && Now < Until)
	{
		SteadyLayout::MarkVeiled(ChildSlot.GetWidget().Get());
		return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, Unseen(InWidgetStyle), bParentEnabled);
	}
	return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
}

namespace
{
	TAutoConsoleVariable<int32> CVarCalmMenus(
		TEXT("tc.Speed.CalmMenus"), 0,
		TEXT("1: a card drawn smaller to fit the screen (the start screen, the month's card, the research chart) keeps the scale it found while nothing it is found from has changed, and its text is measured once a frame. 0: it is measured twice a frame, at full size and at its scale, every line shaped afresh each time, as before. The same picture either way. Set by release 2's ship list."));
}

void SFitBox::Construct(const FArguments& InArgs)
{
	SScaleBox::Construct(SScaleBox::FArguments()
		.Stretch(EStretch::ScaleToFit)
		.StretchDirection(EStretchDirection::DownOnly)
		.HAlign(InArgs._HAlign)
		.VAlign(InArgs._VAlign)
		[
			InArgs._Content.Widget
		]);
}

bool SFitBox::CustomPrepass(float LayoutScaleMultiplier)
{
	SWidget& Inside = ChildSlot.GetWidget().Get();
	const FVector2D Room(GetPaintSpaceGeometry().GetLocalSize());
	// (NeedsPrepass: something has asked for this box itself to be measured again, as Unreal's own does when it is drawn
	// in a room of another size.)
	if (bFound && !NeedsPrepass() && FoundScale == LayoutScaleMultiplier && FoundRoom.Equals(Room) && Inside.GetVisibility() != EVisibility::Collapsed
		&& CVarCalmMenus.GetValueOnAnyThread() != 0)
	{
		Inside.SlatePrepass(LayoutScaleMultiplier * GetRelativeLayoutScale(0, LayoutScaleMultiplier));
		if (FVector2D(Inside.GetDesiredSize()).Equals(FoundSize, 0.0))
		{
			return false; // (measured, at the scale it is drawn at: nothing more to do)
		}
	}
	bFound = true;
	FoundScale = LayoutScaleMultiplier;
	FoundRoom = Room;
	return SScaleBox::CustomPrepass(LayoutScaleMultiplier);
}

FVector2D SFitBox::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	FoundSize = FVector2D(ChildSlot.GetWidget()->GetDesiredSize()); // (its content has just been measured at the scale found)
	return SScaleBox::ComputeDesiredSize(LayoutScaleMultiplier);
}
