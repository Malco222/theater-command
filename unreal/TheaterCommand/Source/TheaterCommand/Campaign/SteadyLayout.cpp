// Theater Command: an original WW2 strategy game. Personal, non-commercial.

#include "Campaign/SteadyLayout.h"

#include "HAL/PlatformTime.h"
#include "Layout/ArrangedWidget.h"
#include "Layout/Geometry.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Types/ISlateMetaData.h"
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
	void Look(SWidget& Widget, bool& bMeasure, TArray<TSharedRef<SWidget>>& New)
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
			Children->ForEachWidget([&bMeasure, &New](SWidget& Child)
			{
				Look(Child, bMeasure, New);
			});
		}
	}
}

namespace SteadyLayout
{
	void Hold(SWidget& Root, float LayoutScale, TFunctionRef<void(const TSet<TSharedRef<SWidget>>&, TMap<TSharedRef<SWidget>, FArrangedWidget>&)> FindGeometries)
	{
		static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("TheaterSteadyOff")); // (for a test of the old way)
		if (bOff)
		{
			return;
		}
		static const bool bNote = FParse::Param(FCommandLine::Get(), TEXT("TheaterLayoutWatch"));
		const double Began = bNote ? FPlatformTime::Seconds() : 0.0;
		bool bMeasure = false;
		TArray<TSharedRef<SWidget>> New;
		Look(Root, bMeasure, New);
		if (bMeasure || New.Num() > 0)
		{
			Root.SlatePrepass(LayoutScale);
			++Measured;
		}
		// The new lines and boxes: laid out on paper as the frame will be drawn, each is told the width it will be drawn
		// at, and all is measured again. Twice at most, for a box whose width turns on a line beside it.
		for (int32 Round = 0; Round < 2 && New.Num() > 0; ++Round)
		{
			const TSet<TSharedRef<SWidget>> Find(New);
			TMap<TSharedRef<SWidget>, FArrangedWidget> Found;
			FindGeometries(Find, Found);
			bool bChanged = false;
			for (const TPair<TSharedRef<SWidget>, FArrangedWidget>& Each : Found)
			{
				const float Width = static_cast<float>(Each.Value.Geometry.GetLocalSize().X);
				SWidget& Widget = Each.Key.Get();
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
	}
}
