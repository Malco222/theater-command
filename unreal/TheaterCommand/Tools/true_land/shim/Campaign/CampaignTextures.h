#pragma once
#include "../engine.h"

// The table's pictures: only their levels, and how many were made of them.
namespace CampaignTextures
{
	struct FLevels
	{
		int32 Width = 0, Height = 0;
		bool bColour = false;
		TArray<TArray<FColor>> Each;
		TArray<FIntPoint> Sizes;
	};
	void MakeLevels(int32 Width, int32 Height, const TArray<FColor>& Pixels, bool bColour, FLevels& Out, bool bAside = false);
	UTexture2D* CreateFromLevels(const FLevels& Levels, bool bTile, const FName& Name, bool bSharp = false, bool bSlant = false);
}
