#pragma once

#include <cstdint>
#include <string>
#include <vector>

/**
 * (Release 2, the row cardpaint.) A warship on a unit's card as the sea battles draw her: which of their files is hers, and where a
 * carrier's aircraft stand on her deck, which the files leave empty. The cards had the campaign's own ships, built in code to be
 * seen an inch long on the map.
 *
 * Plain C++, no engine: Campaign/CampaignCardShips.cpp builds her, and Tools/unit_card looks at her through the cards' cameras.
 */
namespace CardShip
{
	/** Whether Kind is one of the warships that a card names ("Battleship" of "Battleship:UK"). */
	bool OnCards(const std::string& Kind);

	/** Her files in Content/Models/Ships without their ".json", the one of her own navy first and then the plain one, as the sea
	 * battles look for them (Battle/AirStage.cpp, ShipFileOf). */
	std::vector<std::string> FilesOf(const std::string& Kind, const std::string& Nation);

	/** The model of the fighter on a carrier's deck. Year: the one that the country's fighter designers have reached. */
	std::string DeckPlane(const std::string& Nation, int Year);

	/** Where an aircraft stands: the middle of the machine over the deck, in the studio's axes (ahead is -X, right is -Y). */
	struct Spot
	{
		double X = 0.0, Y = 0.0, Deck = 0.0;
	};
	/** How high the middle of an aircraft on her wheels stands over the deck, metres. */
	inline constexpr double Stands = 2.1;
	/** The air group ranged aft of the island, two abreast. At: the ship's points in the studio's axes, three numbers each, Metre to
	 * the metre; Corners: three a triangle, wound either way. A spot where something stands in the way is left out. */
	std::vector<Spot> Park(const std::vector<float>& At, const std::vector<uint32_t>& Corners, double Metre);
}
