#pragma once

#include "Battle/SeaRush.h"
#include "Battle/SeaSoak.h"
#include "Battle/ShipCrewFleet.h"

#include <vector>

/**
 * Where the film camera stands aboard a ship that is hit (release 2, the row "seadamage" over "seaaboard" and "crewstations";
 * Battle/SEA-GRAND.md, "Struck, from her own deck"; the owner, 25 December 2026: "do the same for land battles and sea battles",
 * "make it realistic and cinimatic feeling"). Her crew has acted it all along (ShipCrew::Crew: men thrown down by the burst, men
 * who duck, and then the hose parties running to the fire), and until now every picture of a hit was made from a mile off.
 *
 * Two pictures. The blow: the cut is to her deck in the very moment the shell bursts on her, from among the men it throws down, near
 * enough to feel and never nearer than its fragments go; then the camera turns after those who get up and run. And the hoses:
 * over the shoulders of the men who hold one, or beside them, with the water going into the fire before them.
 *
 * The blow is seen from the places tried on her finest model for the men's run to their guns (SeaRush::Stand), so nothing is baked
 * for this. Where a hose party stands is known only once it stands there: beside those places the ones close about it are tried
 * against her decks' heights (Around).
 *
 * Her own frame, as the crews have it: x ahead of amidships, y to starboard, z up from her waterline, metres. Plain C++, no engine.
 */
namespace SeaDamage
{
	using FreeEye::Vec;
	using SeaSoak::Barrel;
	using SeaSoak::Floor;

	enum class Part
	{
		Blow, // a shell or a bomb bursts on her
		Hoses // her men fight the fire
	};
	/** The picture's width (degrees), and the seconds it stands. */
	inline constexpr double Lens(Part What) { return What == Part::Blow ? 60.0 : 52.0; }
	inline constexpr double Stands(Part What) { return What == Part::Blow ? 6.6 : 7.0; }
	/** 0 to 1: how far it has turned from its first look to its last, so many seconds after the cut. */
	double Turned(Part What, double Seconds);
	/** Her men every so many seconds, so often after now (ShipCrew::Fleet::Foresee). */
	inline constexpr double Every = 0.5;
	inline constexpr int Many = 13;
	/** A picture worth less is not cut to. */
	inline constexpr double Least = 0.42;

	struct Scene
	{
		Part What = Part::Blow;
		Vec Fire;                 // where it burst, or burns: the deck there
		double Hard = 2.0;        // Blow: how hard, as her crew has it (ShipCrew::Happening::Hard)
		Vec Front, Back;          // Hoses: where the man at the nozzle stands, and the end of the clear deck behind him
		int Hands = 0;            // Hoses: how many they are
		Vec Lee;                  // the way smoke goes over her deck, metres a second
	};
	/** How near to a blow that hard a camera may stand, metres. */
	double Safe(double Hard);

	/** The house of a great gun as it is turned now: a box about its pivot. */
	struct House
	{
		Vec Pivot;
		double Way = 0.0; // degrees from her bow toward starboard
		double Ahead = 0.0, Behind = 0.0, Side = 0.0, Foot = 0.0, Roof = 0.0;
	};
	/** Her great guns, and those of their houses that are turned out of where her decks' heights have them; and for a place that was
	 * not baked, the masts and light guns that those heights leave out. */
	struct Guns
	{
		std::vector<Barrel> Barrels, Masts;
		std::vector<House> Houses;
	};
	Guns GunsOf(const std::vector<Barrel>& Barrels, const Floor& Her);

	struct Shot
	{
		Vec Eye0, Eye1;
		double Yaw0 = 0.0, Yaw1 = 0.0, Up0 = 0.0, Up1 = 0.0; // degrees, as SeaRush::Shot
		double Worth = 0.0;                                  // 0 to 1; 0: none
		double Fire = 0.0, Men = 0.0;                        // how much of the burst or the fire is seen, how many men at a time
		double Steel = 0.0, Lit = 0.0;                       // how much of the picture is her, and how much of that the sun is on
		double Smoke = 0.0;                                  // how deep in the smoke it stands, 0 to 1
		double Barred = 0.0;                                 // how much of its middle something of hers close by takes
	};

	/** A place that was not baked: how far off her steel is every way from it, by her decks' heights alone (Bulk: with what stands about on
	 * them, which counts close by). */
	SeaRush::Stand Around(const Vec& Eye, double Yaw, const Floor& Her, const Floor& Bulk);
	/** Places about a hose party worth trying: behind it, and beside it. */
	void Places(const Scene& Of, const SeaRush::Crew& Then, const Floor& Her, const Floor& Bulk, std::vector<SeaRush::Stand>& Out);
	/** The best picture from that stand. Sun: the way to it (0, 0, 0: not known, or night). */
	Shot Judge(const SeaRush::Stand& From, const SeaRush::Crew& Then, const Scene& Of, const Guns& Great, const Vec& Sun, const Floor& Her);
}
