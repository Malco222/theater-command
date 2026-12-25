#pragma once

#include "Battle/CardGround.h"

#include <cstdint>
#include <string>
#include <vector>

/** What is seen behind a machine on her card (Battle/CardGround), looked at through each of the studio's cameras as
 * Campaign/CampaignMapActor.cpp sets them: the small picture, the large one and the turning one, that one from eight sides. */
namespace CardGroundCheck
{
	struct Shape
	{
		std::string Name;
		CardGround::Place Of = CardGround::Place::Field;
		std::vector<float> At;          // three a point, the studio's axes, centimetres, from her middle
		std::vector<uint8_t> Colour;    // four a point
		std::vector<uint32_t> Corners;  // from either side
		std::vector<float> Outermost;   // (UnitCard::Frame's, the studio's axes, centimetres)
		double Radius = 100.0, Half[3] = { 100.0, 100.0, 100.0 };
		double Ground = -50.0;          // how high her ground or water lies from her middle
	};
	/** What is wrong, or nothing. Pictures: a folder for a picture of each camera's view (none where empty). */
	std::string Look(const Shape& S, const std::string& Pictures, std::string& OutSaid);
}
