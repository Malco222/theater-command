#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"

class FSlateWindowElementList;
struct FGeometry;
struct FSlateBrush;

/**
 * ---- (release 2, tc.Map.FactorySign; Brian, 24 December 2026: "Make factories more noticeable on the map because they are
 * strategic assets to attack or try to capture"; his pick the same day, "Factory signs and smoking factories")
 *
 * THE FACTORY SIGN. One small stamped plate that says "factories, so many" wherever the game speaks of them: beside a
 * town's name on the campaign map, and on any card or line that asks for a factory. A solid works with its stack, and the
 * count in the typewriter's bold; the plate's metal says whose they are: the kit's brass for the player's own, the
 * alarm's dark red for a country's at war with him, steel for everyone else's. Where he knows some to be out of use the
 * count is of those that work, over all of them ("3/5"), and the plate is burnt dark from behind the first figure on;
 * with none at work, all of it.
 *
 * Drawn by hand into a layer (SizeOf, then Draw), as the plates on the map are; Brush is the sign alone, white on clear
 * to be tinted, for a widget. The caller hands in its own typewriter face, whose size is set here from the plate's height.
 */
namespace TheaterFactorySign
{
	enum class EHand : uint8
	{
		Other, // another country's, at peace with him or on his side
		Own,
		AtWar
	};

	/** The count as it is struck: "5", or "3/5" where two of the five are known to be out of use. */
	FString Figure(int32 Factories, int32 OutOfUse);

	/** The sign alone, white on a clear ground; the kit's own outlined factory where its picture is missing, null where that is too. */
	const FSlateBrush* Brush();

	/** The metal and the ink of a plate. */
	FLinearColor Metal(EHand Hand);
	FLinearColor Ink(EHand Hand);

	/** How large a plate is that stands Tall high (with its dark edge a unit more each way); nothing for no factories. */
	FVector2D SizeOf(int32 Factories, int32 OutOfUse, double Tall, const FSlateFontInfo& Typewriter);

	/** Draws it with its top left corner At, on Layer to Layer + 2. */
	void Draw(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& At, int32 Factories, int32 OutOfUse, EHand Hand, double Tall, const FSlateFontInfo& Typewriter, float Opacity = 1.0f);
}
// ---- (end release 2)
