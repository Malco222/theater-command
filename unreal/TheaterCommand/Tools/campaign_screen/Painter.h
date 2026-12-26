// A picture of the game's screen, painted by the processor.
#pragma once
#include "CoreMinimal.h"
#include "Slate.h"
#include "Things.h"

struct FPicture
{
	int W, H;
	std::vector<uint8> P; // red, green, blue
	std::map<std::string, int> Unknown; // what only the graphics chip can draw, and how often it was asked for
	FPicture(int InW, int InH, const FLinearColor& Ground);
	void Paint(const FSlateWindowElementList& List);
	/** One color over one point; Cover is how much of the point it covers. */
	void Lay(int X, int Y, const FLinearColor& C, float Cover);
	void Row(int X0, int X1, int Y, const FLinearColor& C);
	bool Save(const std::string& File) const;
};
