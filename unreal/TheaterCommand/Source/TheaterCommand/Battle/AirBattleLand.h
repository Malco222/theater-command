#pragma once

#include "Battle/AirCityHouses.h"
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

/** The target's own quarter as it is painted aside (AAirBattle::TownStep; the row "flySharpTown"), and as it lies: its
 * points, which the bombs and the fires go on painting, and how high each stands. */
struct FAirTownMade
{
	AirLand::Frame Frame;
	CampaignTextures::FLevels Levels;
	/** Empty until it is laid. */
	TArray<FColor> Near;
	/** Metres over the ground. */
	TArray<uint8> High;
	double SunX = 0.0, SunY = 0.0;
	double Seconds = 0.0, Asked = 0.0;

	AirCityFire::Houses::Picture Picture()
	{
		return { Frame, reinterpret_cast<uint8_t*>(Near.GetData()), High.GetData(), true };
	}
};
