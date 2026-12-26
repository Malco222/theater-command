#include "Battle/BattleCard.h"

#include "Brushes/SlateColorBrush.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	// (the frame's colours, as the battle screens have them)
	const FLinearColor CardBrass = FLinearColor(FColor::FromHex(TEXT("B08D57")));
	const FLinearColor CardCream = FLinearColor(FColor::FromHex(TEXT("EDE6D6")));
	const FLinearColor CardMuted = FLinearColor(FColor::FromHex(TEXT("A89F8D")));

	/** A face of the game's own from Content/Fonts (both SIL OFL 1.1), or the engine's where the file is not there. */
	FSlateFontInfo CardFace(TSharedPtr<FStandaloneCompositeFont>& Face, const TCHAR* File, float Size)
	{
		if (!Face.IsValid())
		{
			const FString Own = FPaths::ProjectContentDir() / TEXT("Fonts") / File;
			if (!FPaths::FileExists(Own))
			{
				return FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size);
			}
			Face = MakeShared<FStandaloneCompositeFont>();
			FTypefaceEntry& Entry = Face->DefaultTypeface.Fonts.Emplace_GetRef(FName(TEXT("Bold")));
			Entry.Font = FFontData(Own, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
		return FSlateFontInfo(Face, Size, FName(TEXT("Bold")));
	}

	/** PT Serif Bold: names and titles. */
	FSlateFontInfo CardSerif(float Size)
	{
		static TSharedPtr<FStandaloneCompositeFont> Face;
		return CardFace(Face, TEXT("PTSerif-Bold.ttf"), Size);
	}

	/** Courier Prime Bold, spaced: what a clerk would have typed. */
	FSlateFontInfo CardTyped(float Size, int32 Spacing)
	{
		static TSharedPtr<FStandaloneCompositeFont> Face;
		FSlateFontInfo Out = CardFace(Face, TEXT("CourierPrime-Bold.ttf"), Size);
		Out.LetterSpacing = Spacing;
		return Out;
	}
}

void SBattleCard::Construct(const FArguments& Args)
{
	Title = Args._Title;
	Date = Args._Date.ToUpper();
	SetVisibility(EVisibility::Visible);
}

void SBattleCard::SetNote(const FString& Words)
{
	if (!Note.Equals(Words, ESearchCase::CaseSensitive))
	{
		Note = Words;
		Invalidate(EInvalidateWidgetReason::Paint);
	}
}

void SBattleCard::SetLeft(double Share)
{
	Left = FMath::Clamp(Share, 0.0, 1.0);
	if (Left < 1.0)
	{
		SetVisibility(EVisibility::HitTestInvisible);
	}
	Invalidate(EInvalidateWidgetReason::Paint);
}

int32 SBattleCard::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const
{
	if (Left <= 0.0)
	{
		return LayerId;
	}
	static const FSlateColorBrush Solid(FLinearColor::White);
	const FVector2D Size = Geometry.GetLocalSize();
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const float Alpha = static_cast<float>(Left);
	auto Fill = [&](double X, double Y, double Wd, double Ht, const FLinearColor& Ink, int32 Layer)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + Layer, Geometry.ToPaintGeometry(FVector2D(Wd, Ht), FSlateLayoutTransform(FVector2D(X, Y))), &Solid,
			ESlateDrawEffect::None, FLinearColor(Ink.R, Ink.G, Ink.B, Ink.A * Alpha));
	};
	auto Centred = [&](const FString& Words, double Y, const FSlateFontInfo& Face, const FLinearColor& Ink)
	{
		if (!Words.IsEmpty())
		{
			const double Wide = static_cast<double>(Measure->Measure(Words, Face).X);
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + 1, Geometry.ToPaintGeometry(FVector2D(Wide + 8.0, 80.0), FSlateLayoutTransform(FVector2D((Size.X - Wide) * 0.5, Y))),
				Words, Face, ESlateDrawEffect::None, FLinearColor(Ink.R, Ink.G, Ink.B, Ink.A * Alpha));
		}
	};
	Fill(0.0, 0.0, Size.X, Size.Y, FLinearColor::Black, 0);
	// (a long name a size smaller, so that it keeps to the middle two thirds)
	float Points = 34.0f;
	while (Points > 18.0f && static_cast<double>(Measure->Measure(Title, CardSerif(Points)).X) > Size.X * 0.68)
	{
		Points -= 2.0f;
	}
	const double Middle = Size.Y * 0.5;
	Centred(Title, Middle - 30.0 - static_cast<double>(Points) * 1.35, CardSerif(Points), CardCream);
	Fill(Size.X * 0.5 - 60.0, Middle - 8.0, 120.0, 1.0, CardBrass, 1);
	Centred(Date, Middle + 12.0, CardTyped(13.0f, 60), CardMuted);
	Centred(Note, Size.Y - 64.0, CardTyped(10.0f, 60), FLinearColor(CardMuted.R, CardMuted.G, CardMuted.B, 0.6f));
	return LayerId + 1;
}

FReply SBattleCard::Taken() const
{
	const TSharedPtr<SWidget> Keys = Keeper.Pin();
	return Keys.IsValid() ? FReply::Handled().SetUserFocus(Keys.ToSharedRef(), EFocusCause::SetDirectly) : FReply::Handled();
}

FReply SBattleCard::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return Taken();
}

FReply SBattleCard::OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return Taken();
}

FReply SBattleCard::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled();
}

FReply SBattleCard::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled();
}

FReply SBattleCard::OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled();
}

FReply SBattleCard::OnTouchGesture(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled();
}
