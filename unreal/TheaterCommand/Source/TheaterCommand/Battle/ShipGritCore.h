#pragma once

#include <string>

/**
 * The finer ships' worn steel (the row "shipgrit"): which of the ink's kinds each of a ship's paints is, for
 * Battle/ShipGritInk.inl (the text of the material M_ShipSteel). Plain C++, no engine: Tools/ship_grit holds it to every
 * finer ship's list of paints.
 */
namespace ShipGritCore
{
	/** What a point is painted as; None is left as her file has it (her men, boats, ropes, flags, glass). */
	enum class Kind { None = 0, Hull = 1, Upper = 2, Deck = 3, Planks = 4, Boot = 5, Antifoul = 6, Steel = 7, Flight = 8 };

	/** By the paint's name in her file (tools/battle-models' ship paints). */
	inline Kind KindOf(const std::string& Paint)
	{
		if (Paint == "hull" || Paint == "hull.on") return Kind::Hull;
		if (Paint == "upper" || Paint == "upper.on" || Paint == "light" || Paint == "door" || Paint == "seam") return Kind::Upper;
		if (Paint == "deck" || Paint == "roof" || Paint == "lino") return Kind::Deck;
		if (Paint == "planks" || Paint == "plankline") return Kind::Planks;
		if (Paint == "flight") return Kind::Flight;
		if (Paint == "boot") return Kind::Boot;
		if (Paint == "antifoul") return Kind::Antifoul;
		if (Paint == "steel" || Paint == "black" || Paint == "gunmetal") return Kind::Steel;
		return Kind::None;
	}

	/** What a point carries to the ink in the mesh's first texture coordinate (half floats, which hold whole numbers to 2,048):
	 * U its kind, with which of the ship's pieces it is on over it, so that two turrets of one build are not worn alike; V how
	 * high over her waterline the piece's own pivot stands, in metres, since a point's place is told from that. */
	struct Mark
	{
		float U = 0.0f, V = 0.0f;
	};
	inline constexpr int Pieces = 126; // (the groups past it share the last one's wear)
	inline Mark MarkOf(Kind What, int Piece, double PivotHigh)
	{
		return { static_cast<float>(static_cast<int>(What) + 16 * (Piece < 0 ? 0 : Piece > Pieces ? Pieces : Piece)), static_cast<float>(PivotHigh) };
	}

	/** A ship's own chance and how worn she is, by her number in the battle: the same each time it is played. The most worn is
	 * as the ink is made, the least at seven tenths of it. */
	struct Worn
	{
		float Her = 0.0f, Strong = 1.0f;
	};
	inline Worn WornOf(int Id)
	{
		const unsigned Mixed = (static_cast<unsigned>(Id) + 1u) * 2654435761u;
		return { static_cast<float>((Mixed >> 8) & 1023u) / 128.0f, 0.7f + 0.3f * static_cast<float>((Mixed >> 20) & 255u) / 255.0f };
	}
}
