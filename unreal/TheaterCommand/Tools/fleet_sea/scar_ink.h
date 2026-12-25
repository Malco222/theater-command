#pragma once
// The holes and the soot that hits leave on a ship (the row "shipscars"), for the cloud's pictures: Battle/ShipGritInk.inl's own
// text, the one the Mac's material holds, behind plain numbers. A file of its own, since its stand-ins for the shader's types
// (Tools/ship_grit/chip.h) and the sea's (chip.h) bear the same names. And the plating under a ship's clean paint (the row
// "shipplates"), the same way: Battle/ShipPlateInk.inl's own text.
#include "Battle/ShipPlateCore.h"
#include "Battle/ShipScarCore.h"
#include "Battle/ShipSeaCore.h"

#include <vector>

namespace ScarInk
{
	/** What is left of a point's paint. At, Face: the place and the way it faces, metres, x toward her bow, y to starboard, z up
	 * from her waterline, as she lies at rest; Paint and Finish (rough, specular): changed in place. Kind: ShipGritCore's.
	 * Pixel: how many metres of her a point of the picture covers. */
	void Lay(const float (&At)[3], const float (&Face)[3], float (&Paint)[3], float (&Finish)[2], int Kind, float Pixel, int Piece, const std::vector<ShipScarCore::Four>& Scars);
	/** The same place's plating, laid before the scars. At: from its own turret's pivot along and across for one of Piece above 0.
	 * Foot: how many metres of her a point of the picture covers along each of her three ways. Lean: what her facing leans by, in
	 * her own frame. Plates, Strakes: ShipPlateCore's. */
	void Plate(const float (&At)[3], const float (&Face)[3], const float (&Foot)[3], float (&Paint)[3], float (&Finish)[2], float (&Lean)[3], int Kind, int Piece, const ShipPlateCore::Four& Plates, const ShipPlateCore::Four& Strakes);
	/** The sea's light on it and the wet along her waterline (the row "shipsealight"; Battle/ShipSeaInk.inl's own text), laid
	 * after the plating. Sun: toward the sun, in her frame. Light, Glow: ShipSeaCore's. Wets Paint and Finish in place; Gives:
	 * what the paint sends on of the light off the water, to be added to what the lamps give (times the paint left at the end). */
	void Sea(const float (&At)[3], const float (&Face)[3], const float (&Sun)[3], float (&Paint)[3], float (&Finish)[2], float (&Gives)[3], int Kind, float Pixel, float HalfLong, const ShipSeaCore::Four& Light, const ShipSeaCore::Four& Glow, float Now);
}
