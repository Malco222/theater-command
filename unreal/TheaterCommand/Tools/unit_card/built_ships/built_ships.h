#pragma once

#include <cstdint>
#include <string>
#include <vector>

/** The warships of the unit cards, which the game builds in code (Campaign/CampaignShips.cpp), made with no engine. */
namespace BuiltShips
{
	/** The studio's axes (her bow toward -X, up Z), in metres, the water at 0. */
	struct Shape
	{
		std::vector<double> At, Out;   // three a point
		std::vector<uint8_t> Colour;   // four a point
		std::vector<uint32_t> Corners; // three a triangle
	};
	/** The names she goes by: Battleship, Carrier, Cruiser, Destroyer, Submarine. */
	std::vector<std::string> Names();
	/** Aircraft: the one that stands on her deck or her catapult, forward along +X as a model's file has it. Not from two threads. */
	bool Make(const std::string& Name, const std::string& Nation, const Shape& Aircraft, Shape& Out);
}
