#pragma once

#include <cstdint>
#include <vector>

/**
 * (Release 2; the Mac's pictures of 25 December 2026: "Greek fighter's card dark on black", and every ship the darkest card of
 * its row.) What a tank, an aircraft or a ship on a unit's card stands before: a field of trodden mud under a low sky, broken
 * cloud over hazy country far below, a grey sea. The soldiers' cards have had their meadow since 16 December
 * (Campaign/CampaignBattlePortraits.cpp); a worn, dark machine on the studio's black could hardly be told from it.
 *
 * Plain C++, no engine, for any thread: Campaign/CampaignCardGround.cpp hangs the sheets in the studio, and Tools/unit_card
 * looks at them through each of the studio's cameras with every machine before them.
 *
 * All of it is measured in the machine's own size (Radius, as UnitCard::Frame and StageModel have it), so that one backdrop,
 * made once, serves a lorry and a battleship: the camera stands as many sizes off from each. The axes are the studio's: a
 * machine's front is toward -X and its right toward -Y, and up is Z. Every surface is meant to be lit as if it faced straight
 * up, so that all of it takes the studio's day evenly.
 */
namespace CardGround
{
	enum class Place : uint8_t { None, Field, Sky, Sea };

	struct Sheet
	{
		std::vector<float> At;         // three a point
		std::vector<uint8_t> Colour;   // four a point, 8-bit sRGB
		std::vector<uint32_t> Corners; // three a triangle: the cross of its first two sides points at the side that is seen
		size_t Points() const { return At.size() / 3; }
	};

	/** What stands still behind her while she turns. From: the way from her to the camera. A field's and a sea's lie about the
	 * point under her middle, her ground or water at 0; a sky's about her middle itself. */
	Sheet Behind(Place Of, const double From[3]);

	/** The mud or the water close round her, which turns with her: the shade under her and the ruts she came by, or the foam
	 * along her sides and her wake. At: her points, three numbers each, from the point under her middle, her ground at 0; Corners:
	 * three a triangle. Nothing for a sky. */
	Sheet Under(Place Of, const std::vector<float>& At, const std::vector<uint32_t>& Corners);

	/** A colour as it is wanted on the screen (8-bit sRGB) as the paint that comes out so in the studio's light, through its lens
	 * and its film. Stops: how much darker than a tank's picture this one is taken. */
	void PaintFor(const double Screen[3], double Stops, uint8_t Out[4]);
	/** The other way about: how a paint is seen. For the tests' pictures. */
	void SeenAs(const uint8_t Paint[4], double Stops, double Screen[3]);

	/** How much darker an aircraft's picture is taken than a tank's, in stops (TakeStudioPicture's -2.2 against -0.9). */
	inline constexpr double SkyStops = 1.3;
}
