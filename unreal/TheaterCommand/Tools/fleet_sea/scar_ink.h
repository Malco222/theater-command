#pragma once
// The holes and the soot that hits leave on a ship (the row "shipscars"), for the cloud's pictures: Battle/ShipGritInk.inl's own
// text, the one the Mac's material holds, behind plain numbers. A file of its own, since its stand-ins for the shader's types
// (Tools/ship_grit/chip.h) and the sea's (chip.h) bear the same names.
#include "Battle/ShipScarCore.h"

#include <vector>

namespace ScarInk
{
	/** What is left of a point's paint. At, Face: the place and the way it faces, metres, x toward her bow, y to starboard, z up
	 * from her waterline, as she lies at rest; Paint and Finish (rough, specular): changed in place. Kind: ShipGritCore's.
	 * Pixel: how many metres of her a point of the picture covers. */
	void Lay(const float (&At)[3], const float (&Face)[3], float (&Paint)[3], float (&Finish)[2], int Kind, float Pixel, int Piece, const std::vector<ShipScarCore::Four>& Scars);
}
