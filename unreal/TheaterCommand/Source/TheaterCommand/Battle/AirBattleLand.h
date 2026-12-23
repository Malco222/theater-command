#pragma once

#include "Battle/AirLand.h"
#include "Campaign/CampaignTextures.h"
#include "CoreMinimal.h"

#include <memory>
#include <vector>

/** The ground's pictures as they are painted aside (AAirBattle::PaintLand): the painter, its three pictures and each
 * one's smaller copies, ready for CampaignTextures::CreateFromLevels on the game thread. The painter is kept for the
 * battle: the craters, and the home field under the opening's take-off (AirBattleHome.cpp), are painted by it. */
struct FAirLandMade
{
	std::unique_ptr<AirLand::Painter> Painter;
	std::vector<AirLand::Frame> Frames;
	TArray<CampaignTextures::FLevels> Levels;
	double Seconds = 0.0;
};
