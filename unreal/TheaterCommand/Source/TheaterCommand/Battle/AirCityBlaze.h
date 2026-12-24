// What the fires of a bombed city burn (release 2, inside the Battle rules card's rows "flyCityBurns" and "flyGroundFire";
// AIR-SCENE.md item 153). Brian, 24 December 2026, of a burning ship: "Make it look great", then "Make this the new go
// forward standard on all graphics". Battle/AirCityFire says which bomb lights a fire and how big; until now each was a round
// place of flames laid over the streets like a camp fire, the houses under it whole. Here the fire has houses to burn:
//  - it goes from roof to roof out of the bomb's own place, quickly along a row and slowly over a street, more down the wind
//    than up it, never over water and never twice through one house, so its shape is the town's own and no two are alike;
//  - its flames stand on those roofs (Catch's seats, for the effects kit's BlockFire), each lit as the fire reaches it;
//  - and the painted ground shows it (Paint): a house glows as it burns, and then stands gutted and black.
// Plain C++ with no Unreal types. Looks only: nothing the rules count reads it.
#pragma once

#include "AirLand.h"

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace AirCityFire
{
	/** How a fire spreads through a town and how that looks from the air. */
	struct BlazeTune
	{
		/** The bombs that lit it opened that share of its way at once: those houses burn within Catch seconds. The rest
		 * catch one from another, and by Spread seconds it has all it will have. */
		double Lit = 0.5, Catch = 2.5, Spread = 38.0;
		/** What stands this high at the least (metres) burns: a house's roof, a wood's trees. Lower is a street or a garden. */
		double Roof = 3.0;
		/** What a metre of street, garden or square costs it, a metre of roofs being 1. */
		double Street = 2.4;
		/** Down the wind it goes this much farther than across it, and up the wind as much less. */
		double Downwind = 0.35;
		/** Seconds a house burns before it is gutted. */
		double BurnLeast = 25.0, BurnMost = 150.0;
		/** The houses with flames of their own over the roofs: about this far apart (metres), never more than SeatsMost a fire. */
		double SeatEvery = 22.0;
		int SeatsMost = 36;
	};

	class Blaze
	{
	public:
		/** A burning house the flames stand on. */
		struct Seat
		{
			double X = 0.0, Y = 0.0; // board metres
			double Size = 1.0;       // its flames, as a share of the usual house's
			double After = 0.0;      // seconds from the fire's first moment until it reaches her
		};

		/** A battle begins: nothing burns. Near: the scene's own picture of the ground, on whose texels it all is reckoned.
		 * (WindX, WindY): the way the wind blows, any length. */
		void Begin(const AirLand::Frame& Near, double WindX, double WindY, uint32_t Seed, const BlazeTune& Tune = BlazeTune());

		/**
		 * A fire Across metres wide takes hold at (X, Y) at Air (air seconds): reads what stands there from the country as the
		 * scene painted it, and works out where the fire will go. Its houses with flames of their own, the first it reaches
		 * first; none where nothing stands that could burn and does not already: then nothing of it is drawn.
		 */
		std::vector<Seat> Catch(const AirLand::Country& Land, double Air, double X, double Y, double Across);

		/** How many fires Paint knows. */
		size_t Count() const { return Fires.size(); }

		/**
		 * The ground under fire Which as it is at Air (air seconds): the texels of the scene's picture, four bytes each, red
		 * first or, bBgra, blue first (Unreal's FColor). Box: the texels changed (X0, Y0, X1, Y1 inclusive). False, and nothing
		 * touched, where nothing has changed since the last call.
		 */
		bool Paint(size_t Which, double Air, uint8_t* Pixels, bool bBgra, int Box[4]);

	private:
		struct Texel
		{
			int K = 0, J = 0;    // on Near
			float After = 0.0f;  // seconds until the fire is here
			float Burns = 0.0f;  // seconds a house burns; 0: a street, only blackened
			float Odd = 0.0f;    // 0 to 1, its own
			float Heat = 0.0f;   // 0 to 1, how fiercely, much as its neighbours'
			uint8_t Was[3] = {}; // its colour as the fire came, as Pixels has it
			bool bOut = false;   // gutted: nothing of it changes any more
		};
		struct Fire
		{
			double Start = 0.0;
			std::vector<Texel> Burnt; // in the order the fire reaches them
			size_t Caught = 0;
			uint32_t Beat = 0xFFFFFFFFu;
		};
		std::vector<Fire> Fires;
		std::unordered_map<uint32_t, bool> Taken; // (the texels of Near some fire has or will have)
		AirLand::Frame Ground;
		BlazeTune How;
		double WayX = 0.0, WayY = 0.0;
		uint32_t Own = 1;
	};
}
