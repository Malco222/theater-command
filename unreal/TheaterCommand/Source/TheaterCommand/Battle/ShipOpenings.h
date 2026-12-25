#pragma once

// Where smoke can come out of a ship (the owner, 25 December 2026, of a carrier that was hit: "Shouldn't smoke be coming
// out of the windows? It's not just coming out a random side of the ship"). Smoke fills the rooms round a hit and leaves
// by whatever is open: the hole itself, the portholes and doors near it, a casemate, a hangar's shutters, its lifts.
// Tools/ship_openings/find_openings.py read them off every ship's model into Content/Data/Battle/ship-openings.json; this
// says which of them smoke when she is struck, when, and how thickly. The effects kit draws it.
//
// Plain C++20, engine-free: Tools/ship_openings/run.sh holds it to its word. All in metres, in the game's own frame
// (Battle/ShipDecks.h): her bow toward -X, her right hand at -Y, Z up from her waterline.

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ShipOpenings
{
	enum class Kind : uint8_t { Window, Door, Casemate, Shutter, HangarEnd, Lift, Hatch, Hole };
	/** "window", "door", ... as the file has them. */
	const char* NameOf(Kind What);

	struct Opening
	{
		double X = 0.0, Y = 0.0, Z = 0.0;          // its middle
		double WayX = 0.0, WayY = 0.0, WayZ = 1.0; // the way it faces, of length 1: a side's outward, a hatch's or a lift's up
		double Wide = 0.0, High = 0.0;             // a level one's length and breadth
		double Over = 0.0, Out = 0.0;              // how far her side goes on up above it, and stands out over it (a flight deck, a gallery)
		Kind What = Kind::Hole;
		double After = 0.0; // seconds from the hit until it smokes
		double Share = 1.0; // how thickly, 0 to 1
	};

	/** What struck her, and where: the hole's middle, the way the plating there faces (a deck's up, as it is made), and the
	 * effects kit's size row it burst with ("bomb500", "bomb250", "how150", "how105"), or "torpedo". */
	struct Blow
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
		double WayX = 0.0, WayY = 0.0, WayZ = 1.0;
		std::string Row = "bomb250";
		uint32_t Seed = 0; // (no two hits alike, and the same one the same each time)
	};

	class Table
	{
	public:
		/** Reads the file's text. False, and what was held stays, on a fault: OutError says which. */
		bool Read(const std::string& Json, std::string& OutError);
		bool Empty() const { return Ships.empty(); }
		/** All of hers, by her model's file name ("Akagi"); none for a ship the file does not have. */
		const std::vector<Opening>* Of(const std::string& Ship) const;

		/**
		 * What smokes when she is struck: the hole first, unless it lies under water (a torpedo's), then the openings about it
		 * on the same hand, in the order they begin, each later and thinner the farther the smoke has to come. A ship without
		 * openings, or none near enough: the hole alone. A light shell opens her and smokes nowhere: nothing.
		 */
		std::vector<Opening> Struck(const std::string& Ship, const Blow& By) const;

		/** For a fire that has her over a stretch of her length: the openings of both sides between two places along her, the
		 * most telling first (a lift and a hangar's end before a door, a door before a porthole), none on top of another. */
		std::vector<Opening> Along(const std::string& Ship, double FromX, double ToX, uint32_t Seed) const;

	private:
		std::vector<std::pair<std::string, std::vector<Opening>>> Ships; // by name
	};
}
