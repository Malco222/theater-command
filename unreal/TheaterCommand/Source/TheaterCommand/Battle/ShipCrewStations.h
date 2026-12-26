#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

/**
 * Battle stations (the rows "crewstations" and "flyCrewStations", Battle/DECK-CREW.md): where the men of one ship's class are
 * while only the watch is at its guns, sitting on the deck in a ring, talking, leaning on the rail or below behind one of her
 * doors, and every man's way from there to his post for when the gong rings, up her ladders and into her gun tubs.
 *
 * Worked out once from the steel of her near form, which the game's own knowledge of her decks (ShipDecks, half metres, no thin
 * walls) could not give, by Tools/ship_crew/ways.cpp, and kept in Content/Models/Ships/Stations/<Name>.json. ShipCrewCore has the
 * men run. Plain C++, no Unreal types; her own frame, as ShipCrewCore's.
 */
namespace ShipCrew
{
	struct Place
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
	};

	/** One piece of his way: to there, and how. */
	struct Stretch
	{
		enum class By : uint8_t
		{
			Foot,
			Rungs,  // up or down a ladder, his face to it
			Stairs, // a ladder with treads and rails that he runs up
			Over,   // across the top of something, or off a ladder's head
			Hands   // straight up onto it by his hands, or down off it
		};
		Place To;
		By How = By::Foot;
		int Ladder = -1;   // (Rungs) which: Stations::Ladders
		double Edge = 0.0; // (Over) the share of it that lies before the wall he goes over, or before the ledge's edge; 0 not known
	};
	/** Where the man of a post is before the gong. */
	struct Berth
	{
		enum class Is : uint8_t { Sits, Stands, Rail, Below };
		int Post = 0;
		Is How = Is::Stands;
		int With = 0;        // the ring he is one of: they are there together or not at all; Below: which door
		Place At;
		double Facing = 0.0; // radians, as Post::Facing
		std::vector<Stretch> Way;
	};
	/** What stands no higher than this in his way he takes in his run; over anything higher he goes by his hands. */
	constexpr double WallLeast = 0.62;
	/** A ladder he climbs by its rungs. */
	struct Ladder
	{
		Place Foot;                   // on the rungs' own line
		double OutX = 0.0, OutY = 0.0; // from it to whoever climbs, a unit long
		double Top = 0.0;             // the height it leads to
		bool bThought = false;        // her model has none there: the scene draws it
		double Head = 0.0;            // the height he steps off it at: by the ways that go by it
		bool bRim = false;            // and that is a wall's rim, over which he goes down inside, not a deck
		int Beside = 0;               // the first ladder on which a man would hang in one on this: at a corner two are one for them
	};
	/** A door in her upper works. */
	struct Doorway
	{
		Place Sill;                   // its middle, at the deck's height
		double OutX = 0.0, OutY = 0.0; // the way out of it
		bool bShut = false;           // her model has its leaf closed: the scene opens it when they come out
		double Wide = 0.7, High = 1.7, Foot = 0.1, Proud = 0.0; // that leaf's size, how high its foot is over the Sill, and how
		                              // far its face is out from there
	};
	struct Stations
	{
		std::vector<Berth> Berths;
		std::vector<Ladder> Ladders;
		std::vector<Doorway> Doors;
		std::vector<std::array<int, 2>> Of; // by post: his berth on deck and the one below, -1 where he has none

		bool Good() const { return !Berths.empty(); }
		/** Posts that are left out of her plan: those that stay are renumbered as they are there. */
		void Keep(const std::vector<uint8_t>& Stays);
	};
	/** From her file's text, for a crew file of so many points (Plan::NearPoints) and posts. False, with the reason, where it
	 * does not read or is of another crew file: then all her men are always at their posts. */
	bool ReadStations(const std::string& Json, uint32_t NearPoints, size_t Posts, Stations& Out, std::string& OutError);
}
