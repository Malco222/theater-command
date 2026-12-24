#include "Campaign/FactorySign.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Campaign/CampaignTextures.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "Layout/Geometry.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "TheaterCommand.h"

// ---- (release 2, tc.Map.FactorySign: see FactorySign.h)
namespace
{
	// The plate's measures as shares of its height, as drawn for Brian's card of 24 December 2026.
	constexpr double SignSide = 0.86, PadLeft = 0.17, SignToFigure = 0.08, PadRight = 0.22;
	// Courier Prime Bold: its figures stand 0.585 of the letter's size high on a line whose top is 0.782 above their foot.
	constexpr double FigureMiddle = 0.782 - 0.5 * 0.585, FigureHigh = 0.94;

	FSlateFontInfo FigureFace(double Tall, const FSlateFontInfo& Typewriter)
	{
		FSlateFontInfo Face = Typewriter;
		Face.Size = static_cast<float>(FigureHigh * Tall * 0.75); // (a face's size is in points, three of them to four of the screen's units)
		Face.LetterSpacing = 0;
		return Face;
	}

	FVector2D FigureSize(const FString& Said, const FSlateFontInfo& Face)
	{
		return FVector2D(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Said, Face));
	}
}

FString TheaterFactorySign::Figure(int32 Factories, int32 OutOfUse)
{
	const int32 Out = FMath::Clamp(OutOfUse, 0, FMath::Max(Factories, 0));
	return Out > 0 ? FString::Printf(TEXT("%d/%d"), Factories - Out, Factories) : FString::FromInt(FMath::Max(Factories, 0));
}

const FSlateBrush* TheaterFactorySign::Brush()
{
	// (kept for the life of the game, and made with its smaller copies, as the news seals' signs are: drawn 13 to 30
	// units high out of 192, it would crawl as the map moves if it were read from the full size alone)
	static TSharedPtr<FSlateBrush> Kept;
	static bool bLooked = false;
	if (!bLooked)
	{
		bLooked = true;
		const FString Folder = FPaths::ProjectContentDir() / TEXT("CityGlance");
		UTexture2D* Texture = nullptr;
		FImage Image;
		if (FPaths::FileExists(Folder / TEXT("glance-works.png")) && FImageUtils::LoadImage(*(Folder / TEXT("glance-works.png")), Image) && Image.SizeX > 0 && Image.SizeY > 0)
		{
			FImage Pixels;
			Image.CopyTo(Pixels, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
			const TArrayView64<FColor> Seen = Pixels.AsBGRA8();
			TArray<FColor> Colours;
			Colours.Append(Seen.GetData(), static_cast<int32>(Seen.Num()));
			Texture = CampaignTextures::Create(Pixels.SizeX, Pixels.SizeY, Colours, true, false, NAME_None);
		}
		if (!Texture)
		{
			UE_LOG(LogTheater, Warning, TEXT("The factory sign (CityGlance/glance-works.png) could not be read: the outlined one stands in for it"));
			Texture = FImageUtils::ImportFileAsTexture2D(Folder / TEXT("glance-factory.png"));
		}
		if (Texture)
		{
			Texture->AddToRoot();
			Kept = MakeShared<FSlateBrush>();
			Kept->SetResourceObject(Texture);
			Kept->ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
			Kept->DrawAs = ESlateBrushDrawType::Image;
		}
	}
	return Kept.Get();
}

FLinearColor TheaterFactorySign::Metal(EHand Hand)
{
	return FLinearColor(FColor::FromHex(Hand == EHand::Own ? TEXT("C9A04C") : Hand == EHand::AtWar ? TEXT("96281E") : TEXT("969EA3")));
}

FLinearColor TheaterFactorySign::Ink(EHand Hand)
{
	return FLinearColor(FColor::FromHex(Hand == EHand::Own ? TEXT("1F1808") : Hand == EHand::AtWar ? TEXT("FAECD6") : TEXT("181818")));
}

FVector2D TheaterFactorySign::SizeOf(int32 Factories, int32 OutOfUse, double Tall, const FSlateFontInfo& Typewriter)
{
	if (Factories <= 0 || Tall <= 0.0)
	{
		return FVector2D::ZeroVector;
	}
	return FVector2D((PadLeft + SignSide + SignToFigure + PadRight) * Tall + FigureSize(Figure(Factories, OutOfUse), FigureFace(Tall, Typewriter)).X, Tall);
}

void TheaterFactorySign::Draw(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& At, int32 Factories, int32 OutOfUse, EHand Hand, double Tall, const FSlateFontInfo& Typewriter, float Opacity)
{
	if (Factories <= 0 || Tall <= 0.0)
	{
		return;
	}
	static const FSlateRoundedBoxBrush Rounded(FLinearColor::White, 2.0f), Fore(FLinearColor::White, FVector4(2.0f, 0.0f, 0.0f, 2.0f)), Aft(FLinearColor::White, FVector4(0.0f, 2.0f, 2.0f, 0.0f));
	static const FSlateColorBrush Flat(FLinearColor::White);
	const FString Said = Figure(Factories, OutOfUse);
	const FSlateFontInfo Face = FigureFace(Tall, Typewriter);
	const FVector2D Letters = FigureSize(Said, Face);
	const FVector2D Whole((PadLeft + SignSide + SignToFigure + PadRight) * Tall + Letters.X, Tall);
	const int32 Lost = FMath::Clamp(OutOfUse, 0, Factories);
	const double FigureAt = (PadLeft + SignSide + SignToFigure) * Tall;
	// (The Mac's pictures of 24 December: a whole plate gone a shade duller told nobody that Berlin had lost two of its
	// four. The works that stand keep their bright metal, and behind their count the plate is burnt: "2" on brass, "/4" on
	// soot with a breath of the brass left in it. Where none works, all of it is burnt.)
	const FLinearColor Edge(FColor::FromHex(TEXT("0E0B08"))), Pale(FColor::FromHex(TEXT("E4D6BC")));
	const FLinearColor Burnt = FMath::Lerp(Metal(Hand), Edge, 0.84f);
	const bool bNoneWorks = Lost >= Factories, bParted = Lost > 0 && !bNoneWorks;
	const FString Working = bParted ? FString::FromInt(Factories - Lost) : Said;
	const double WorkingWide = bParted ? FigureSize(Working, Face).X : Letters.X, Parting = bParted ? FigureAt + WorkingWide + 0.04 * Tall : Whole.X;
	const FLinearColor Plate = bNoneWorks ? Burnt : Metal(Hand), Struck = bNoneWorks ? Pale : Ink(Hand);
	FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Whole + FVector2D(2.0, 2.0), FSlateLayoutTransform(At - FVector2D(1.0, 1.0))), &Rounded, ESlateDrawEffect::None, Edge.CopyWithNewOpacity(0.92f * Opacity));
	FSlateDrawElement::MakeBox(Out, Layer + 1, Geometry.ToPaintGeometry(FVector2D(Parting, Tall), FSlateLayoutTransform(At)), bParted ? &Fore : &Rounded, ESlateDrawEffect::None, Plate.CopyWithNewOpacity(Opacity));
	if (bParted)
	{
		FSlateDrawElement::MakeBox(Out, Layer + 1, Geometry.ToPaintGeometry(FVector2D(Whole.X - Parting, Tall), FSlateLayoutTransform(At + FVector2D(Parting, 0.0))), &Aft, ESlateDrawEffect::None, Burnt.CopyWithNewOpacity(Opacity));
	}
	FSlateDrawElement::MakeBox(Out, Layer + 1, Geometry.ToPaintGeometry(FVector2D(FMath::Max(Parting - (bParted ? 1.5 : 3.0), 1.0), 1.0), FSlateLayoutTransform(At + FVector2D(1.5, 0.8))), &Flat, ESlateDrawEffect::None,
		FMath::Lerp(Plate, FLinearColor::White, 0.3f).CopyWithNewOpacity(0.75f * Opacity));
	const double Side = SignSide * Tall;
	if (const FSlateBrush* const Works = Brush())
	{
		FSlateDrawElement::MakeBox(Out, Layer + 2, Geometry.ToPaintGeometry(FVector2D(Side, Side), FSlateLayoutTransform(At + FVector2D(PadLeft * Tall, 0.5 * (Tall - Side)))), Works, ESlateDrawEffect::None, Struck.CopyWithNewOpacity(Opacity));
	}
	const double LetterSize = FigureHigh * Tall;
	const FVector2D Foot(FigureAt, 0.5 * Tall - FigureMiddle * LetterSize);
	FSlateDrawElement::MakeText(Out, Layer + 2, Geometry.ToPaintGeometry(FVector2D(WorkingWide, Letters.Y), FSlateLayoutTransform(At + Foot)), Working, Face, ESlateDrawEffect::None, Struck.CopyWithNewOpacity(Opacity));
	if (bParted)
	{
		FSlateDrawElement::MakeText(Out, Layer + 2, Geometry.ToPaintGeometry(FVector2D(Letters.X - WorkingWide, Letters.Y), FSlateLayoutTransform(At + Foot + FVector2D(WorkingWide, 0.0))), Said.RightChop(Working.Len()), Face, ESlateDrawEffect::None,
			Pale.CopyWithNewOpacity(Opacity));
	}
}
// ---- (end release 2)
