#pragma once

#include "CoreMinimal.h"

/** One square of country's trees and their shade, before they are a mesh. */
struct FTrueSquare
{
	// The cards: four points each, all at the card's middle
	TArray<FVector> Points;
	TArray<int32> Faces;
	TArray<FVector2D> Sheet, Corner, Lying; // where on the sheet, which corner of the card (world units, right and up), how much snow
	TArray<FColor> Paint;
	// The dark under them
	TArray<FVector> Dark;
	TArray<int32> DarkFaces;
	TArray<FColor> DarkPaint;
	int32 Trees = 0;
};
