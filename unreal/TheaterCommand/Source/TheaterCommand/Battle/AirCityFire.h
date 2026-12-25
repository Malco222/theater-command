// The city burning after a raid (release 2, the Battle rules card's row "flyCityBurns"; AIR-SCENE.md item 145). Brian,
// 24 December 2026: "realistic like I'm watching a World War II movie". The bombs of a raid struck, their dust drifted off,
// and the city stood as it had before: nothing ever burned. Here some of a level raid's bombs start fires that take hold,
// and the smoke of each climbs over the target until the battle's end.
//
// Which bombs light one, where and how big: this file, plain C++, for Unreal and the tests alike. What a fire looks like:
// the effects kit's oil fire of the kind "city" (oil_fires.city in Content/Effects/battle-fx.json). Looks only: nothing the
// rules count reads it, and it asks nothing of the show's own dice.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace AirCityFire
{
	/** One fire, as the effects kit is to be asked for it. */
	struct Fire
	{
		int Number = 0;          // 0 the raid's first
		double X = 0.0, Y = 0.0; // board metres
		double LitAt = 0.0;      // the air second it catches, a moment after its bomb's burst
		double Across = 0.0;     // metres, once it has taken hold
	};

	/** How often and how big. */
	struct Tune
	{
		/** The share of a 250 kg bomb's strikes that light one: among houses and works, and in a wood. Twice the bomb, twice
		 * the share; less as more burn, down to none at Most. None on open ground or water. */
		double Town = 0.2, Woods = 0.06;
		/** No fire within this of another (metres): the bomb that would have lit it leaves its chance to the next. */
		double Apart = 130.0;
		/** Air seconds from a burst until its fire catches. */
		double AfterLeast = 0.6, AfterMost = 5.0;
		/** Metres across: a street's worth of houses to a whole works. */
		double AcrossLeast = 55.0, AcrossMost = 130.0;
		/** At most this many fires a battle: each keeps some hundred pieces of the kit's room for as long as it burns. */
		int Most = 16;
		/** With the filmed fire on, fires that go from house to house (Battle/AirCityBlaze, AIR-SCENE.md item 153): whole
		 * blocks and wider, closer together, so that a raid's are one burning quarter of the town and its smoke one. Fewer,
		 * for each has a house's flames for every few houses. */
		static Tune Blocks()
		{
			Tune T;
			T.Town = 0.42;
			T.Apart = 110.0;
			T.AcrossLeast = 130.0;
			T.AcrossMost = 280.0;
			T.AfterLeast = 0.2; // (alight while the bombardier still looks down at them)
			T.AfterMost = 1.8;
			T.Most = 12;
			return T;
		}
	};

	/**
	 * A raid's fires. Struck is asked of every bomb that lands, in the order they land. The chance is not thrown for each
	 * bomb alone: it is saved up from bomb to bomb and a fire lit when it is full, so a raid of a hundred bombs on houses
	 * lights about as many every time and a stick across the river none; the seed says where in the raid they fall.
	 */
	class City
	{
	public:
		void Begin(uint32_t InSeed, const Tune& InTune = Tune());
		/** A bomb of Kilograms landed at Air (air seconds) on "town", "woods", "earth" or "water" (AirLand::BurstsOn): the
		 * fire it lights, or null. */
		const Fire* Struck(double Air, double X, double Y, double Kilograms, const std::string& Ground);
		const std::vector<Fire>& Fires() const { return Lit; }

	private:
		Tune How;
		uint32_t Seed = 1;
		uint32_t Thrown = 0;
		double Saved = 0.0, Full = 1.0;
		std::vector<Fire> Lit;
		double Throw();
	};
}
