// The fires of a bombed city on the sharp picture of the town under them (release 2, the row "flySharpTown";
// AIR-SCENE.md item 154). Battle/AirCityBlaze burns a town of 8 m a point, where a house is one point; seen through the bomb
// aimer's sight or the last look back that is a map with fire on it. On a picture of 2 m a point there are houses to burn, one
// by one: the fire breaks through a roof and the rooms under it glow, the great blocks brightest and longest and the streets
// dark between them; then the roof is gone and the walls stand round black rooms, some grey with ash, and here and there a
// house stands that it passed by.
// The picture's fourth byte is its own light: 255 where a point has none, less the hotter it glows (the material M_AirTown
// lights it; without that material only its colour tells it).
// Plain C++ with no Unreal types. Looks only: nothing the rules count reads it.
#pragma once

#include "AirCityBlaze.h"

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace AirCityFire
{
	/** How the houses of a town burn, seen close enough to tell one from the next. */
	struct HouseTune
	{
		/** How the fire goes from one to another, as Battle/AirCityBlaze has it. */
		BlazeTune Way;
		/** A house and its yard: along its row and across it, metres. */
		double Long = 15.0, Deep = 11.0;
		/** The share of houses it goes past. */
		double Spared = 0.1;
		/** The blocks that burn fiercely lie about this far apart (metres), and this share of the houses is in them. */
		double GreatEvery = 75.0, Great = 0.4;
		/** Seconds a house burns: one of the many, and one of a great block. */
		double FewLeast = 14.0, FewMost = 90.0, GreatLeast = 90.0, GreatMost = 240.0;
		/** The flames that stand over the roofs: the great blocks' first, then this many small ones between them. */
		int GreatSeats = 8, SmallSeats = 20;
		/** Size of a small flame, the least and what chance adds to it, shares of the kit's own. */
		double SmallLeast = 0.48, SmallMore = 0.27;
		/** Roof beams painted across the glow as even stripes, as before 25 December 2026: from the air they read as courses of
		 * orange brick. */
		bool bBeams = false;

		/** As it was before then ("-TheaterAirOldBlocks"). */
		static HouseTune Before()
		{
			HouseTune Old;
			Old.GreatSeats = 5;
			Old.SmallSeats = 12;
			Old.SmallLeast = 0.28;
			Old.SmallMore = 0.35;
			Old.bBeams = true;
			return Old;
		}
	};

	class Houses
	{
	public:
		/** The scene's sharp picture of the town: its texels (four bytes; bBgra: blue first, Unreal's FColor) and how high each
		 * stands over the ground, a byte of metres. */
		struct Picture
		{
			AirLand::Frame Frame;
			uint8_t* Pixels = nullptr;
			const uint8_t* High = nullptr;
			bool bBgra = false;
		};

		/** A battle begins: nothing burns. (WindX, WindY): the way the wind blows, any length. (SunX, SunY): toward the sun. */
		void Begin(double WindX, double WindY, double SunX, double SunY, uint32_t Seed, const HouseTune& Tune = HouseTune());

		/** Whether a fire Across metres wide at (X, Y) is this one's: all it could reach lies on the picture. */
		bool Holds(const Picture& Town, double X, double Y, double Across) const;

		/** As Blaze::Catch: a fire Across metres wide takes hold at (X, Y) at Air. None where it is not this one's (Holds), or
		 * nothing stands that could burn and does not already. */
		std::vector<Blaze::Seat> Catch(const Picture& Town, double Air, double X, double Y, double Across);

		size_t Count() const { return Fires.size(); }

		/** As Blaze::Paint: the town under fire Which as it is at Air. Box: the texels changed. False: none were. */
		bool Paint(const Picture& Town, size_t Which, double Air, int Box[4]);

	private:
		/** One house. */
		struct Lot
		{
			float After = 0.0f;  // seconds until the fire is in it
			float Burns = 0.0f;  // seconds it burns; 0: the fire passes it by
			float Heat = 0.0f;   // 0 to 1, how fiercely
			float Odd = 0.0f;    // 0 to 1, its own
		};
		struct Texel
		{
			uint32_t At = 0;     // on the picture
			uint16_t Of = 0;     // its house, on the fire's list; a street's texel: the house the fire came from
			uint8_t Odd = 0;     // its own
			uint8_t Wall = 0;    // 0: a room; else how much of it is wall
			uint8_t Lit = 0;     // how much light falls on it, once the roof is gone
			uint8_t Heap = 0;    // how fiercely it burns beside the rest of its house
			bool bOuter = false; // (a wall to a street or a yard, not to the next house)
			bool bStreet = false;
			bool bOut = false;   // nothing of it changes any more
			bool bWas = false;
			uint8_t Was[3] = {}; // its colour as the fire came, red first
			float After = 0.0f;
		};
		struct Fire
		{
			double Start = 0.0;
			std::vector<Lot> Lots;
			std::vector<Texel> Burnt; // in the order the fire reaches them
			size_t Caught = 0;
			uint32_t Beat = 0xFFFFFFFFu;
		};
		std::vector<Fire> Fires;
		std::unordered_map<uint32_t, bool> Taken; // (the cells of the picture some fire has or will have)
		HouseTune How;
		double WayX = 0.0, WayY = 0.0, SunX_ = 0.0, SunY_ = 0.0;
		uint32_t Own = 1;
	};
}
