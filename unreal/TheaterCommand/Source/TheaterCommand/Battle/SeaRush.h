#pragma once

#include "Battle/FreeEye.h"
#include "Battle/ShipCrewFleet.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

/**
 * Where the film camera can stand on a ship while her men run to their guns (release 2, the row "seaopening" over "seaaboard" and
 * "crewstations"; Battle/SEA-GRAND.md, "The alarm"): men at ease at her rail as the gong rings, then the rush along her decks and
 * up her ladders. SeaDirector chooses the moment, Battle/SeaAboard hands it over; this is the choice of the place.
 *
 * Her men's ways are known beforehand (ShipCrew::Stations), who takes which and when is not: that is each crew's own chance. So
 * the work is in two halves. Tools/sea_aboard/bake.sh tries thousands of places on her decks and just off her rails against her
 * finest model, triangle by triangle, with crew after crew running past, and writes the few best of each ship into
 * Content/Data/SeaRush.json, each with a coarse picture of how far off her steel is every way it can look (Stand::Far). The game
 * then looks five seconds ahead at where the men of this very ship will be (ShipCrew::Fleet::Foresee) and judges those few places
 * by them: whom it would see, how near and how clear, and the way to turn the camera with them. A place a man would run through
 * is none.
 *
 * The same Judge decides in the tool and in the game. Her own frame, as the crews have it: x ahead of amidships, y to starboard, z
 * up from her waterline, metres. Plain C++, no engine.
 */
namespace SeaRush
{
	using FreeEye::Vec;

	/** What each stand knows of her steel: cells of Cell degrees, Wide across about its Yaw and Tall up from Low. */
	inline constexpr int Wide = 36, Tall = 16;
	inline constexpr double Cell = 3.5, Low = -36.0;
	inline constexpr size_t Cells = static_cast<size_t>(Wide) * static_cast<size_t>(Tall);

	/** The picture's width, degrees. */
	inline constexpr double Lens = 56.0;

	/** What of it is filmed. */
	enum class Part : uint8_t
	{
		Ease, // off watch at her rail or about her deck, and the gong
		Rush  // along her decks and up her ladders
	};
	inline constexpr int Parts = 2;

	struct Stand
	{
		Vec Eye;
		double Yaw = 0.0;      // degrees from her bow toward starboard
		double Good[Parts] = {}; // what the tool's crews made of it, 0 to 1
		std::array<uint8_t, Cells> Far{}; // rows from the lowest, each from port to starboard: her nearest steel there (Metres)
	};
	/** How far off steel is, as a stand keeps it, 0 to 63: finer near by; 63: none within 50 m. */
	uint8_t CodeOf(double Metres);
	double Metres(uint8_t Code);

	/** What is known of one ship. */
	struct Hers
	{
		uint32_t NearPoints = 0;
		std::vector<Stand> Stands;
	};
	/** Content/Data/SeaRush.json: by the finer model's name. False, with the reason, where it does not read. */
	bool Read(const std::string& Json, std::map<std::string, Hers>& Out, std::string& OutError);
	/** A stand's Far as that file has it, one printed character a cell. */
	std::string Written(const std::array<uint8_t, Cells>& Far);

	using Crew = std::vector<std::vector<ShipCrew::Foreseen>>;

	/** A shot of them: from Eye, turning evenly from the first look to the last. */
	struct Shot
	{
		Vec Eye;
		double Yaw0 = 0.0, Yaw1 = 0.0, Up0 = 0.0, Up1 = 0.0; // degrees
		double Worth = 0.0; // 0 to 1; 0: none
		double Men = 0.0;   // how many are seen at a time
		double Nearest = 0.0; // how near one comes to the camera, metres
	};
	/** The best shot of what a crew does (Then, every Every seconds of it) from that stand. Sun: the way to it in her own frame (0, 0,
	 * 0: not known). */
	Shot Judge(const Stand& From, const Crew& Then, double Every, Part What, const Vec& Sun);
	/** How near to a camera at Eye one of them comes, metres on the level: those only whose bodies reach its height. */
	double Passes(const Vec& Eye, const Crew& Then);
	/** No nearer than that: he would run through the camera. */
	inline constexpr double Clear = 0.95;
	/** The way a look goes, a unit long. */
	Vec WayOf(double Yaw, double Up);
}
