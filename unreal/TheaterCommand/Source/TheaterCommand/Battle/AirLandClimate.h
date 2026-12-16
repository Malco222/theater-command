#pragma once

#include <string>

/**
 * The country under a raid with no stage, by where and when it is (the air battle's ground, Battle/AirLand): which
 * climate the target lies in, the season there that month, and the paint and lie of the fields, woods, tracks, roofs and
 * sea that climate gives. Plain C++, no engine, so that the cloud test (Tools/air_ground) checks exactly what the game
 * paints.
 *
 * The climate is read from the art director's climate table (Battle/WorldClimate.h, the land battle's LandScape::ClimateAt
 * table, not a second map), as LandScape's CountryOf reads it:
 * - North: the north German plain's four seasons, AirLand's own since round 1 (Bremen), for every place the table does
 *   not give another country below (Europe, the Mediterranean, Russia, North America, the temperate south) and for a
 *   place not known: the very values of before, to the bit;
 * - Tropic: the wet tropics (the table's "jungle", and its "monsoon" outside Asia): rain forest, rubber and coconut
 *   estates, clearings of lalang and secondary scrub, red laterite tracks, no hedges, no conifers and no winter;
 * - RiceSouth: monsoon Asia's rice country without a winter (Burma, Siam, Indochina, Bengal, Java, south China below
 *   26 degrees): small bunded paddies, dry and straw-coloured after the harvest, bare and cracked in the hot weather,
 *   flooded and water-bright with the monsoon, green, then gold;
 * - RiceNorth: rice country with a winter (Japan south of Hokkaido, Korea, the Yangtze and Szechwan): drained paddies and
 *   winter wheat, flooded for transplanting in spring with the rape in flower, deep green in summer, gold in October;
 *   cedar and pine on the hills and grey tile roofs;
 * - NorthChina: the loess and the North China plain and Manchuria: buff tilled loess, winter wheat, kaoliang and millet
 *   (the ripe kaoliang red-brown), poplars and willows, almost no woods, pale loess roads;
 * - DryPlain: the plains of India and the Indus: green wheat and mustard in the cool weather, gold stubble and dust in
 *   the hot, the monsoon's green and flooded rice, mango groves;
 * - Savanna: the dry tropics (northern Australia, the table's "savanna"): spear grass green in the wet and straw in the
 *   dry, red earth, open eucalypt woodland, fire scars late in the dry, few homesteads, iron roofs.
 * South of the equator the season is the opposite one: a month there is painted as the northern month six away.
 */
namespace AirLandClimate
{
	enum class Climate
	{
		North,
		Tropic,
		RiceSouth,
		RiceNorth,
		NorthChina,
		DryPlain,
		Savanna,
		Count
	};
	const char* NameOf(Climate C);

	/** A colour as the pictures hold it (sRGB, 0 to 255). */
	struct Colour
	{
		int R = 0, G = 0, B = 0;
	};
	/** A colour as the painter mixes it (AirLand's ink: sRGB as floats, and the height of what is painted, metres). */
	struct Tone
	{
		float R = 0.0f, G = 0.0f, B = 0.0f, H = 0.0f;
	};

	/** One season's farmland and woods at its middle month (the four of a climate: December to February, March to May,
	 * June to August, September to November, as the north has them). */
	struct Paint
	{
		Colour Pasture, WetPasture, Cereal, Plough, Stubble, Fallow, Bright; // Bright: rape in flower or ripe corn (north)
		Colour Conifer, Broadleaf, Hedge, Garden, Grass;
		double Share[7]; // the fields' shares: pasture, cereal, plough, stubble, fallow, bright, root (the rest)
		double Bare;     // how bare the broadleaf trees are (1 in the north's winter)
	};
	/** A month's season, mixed from the two seasons it lies between. */
	struct Season
	{
		Tone Pasture, WetPasture, Cereal, Plough, Stubble, Fallow, Bright;
		Tone Conifer, Broadleaf, Hedge, Garden, Grass;
		double Share[7] = { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
		double Bare = 0.0;
	};

	/** The lie of a climate's country and its paints that do not turn with the season. North's are AirLand's own of
	 * before, the defaults here: each scale 1 and each colour the literal AirLand painted. */
	struct Lay
	{
		// (scales of the painter's character, Painter::Impl::Character's after the terrain's: hedges' share of the block
		// borders, the strips' widths, their lengths, the blocks' size, the woods' and plantations' shares, villages a
		// cell; and the share of villages with a church)
		double Hedges = 1.0, Strips = 1.0, Lengths = 1.0, Blocks = 1.0, Forest = 1.0, Plant = 1.0, Villages = 1.0, Churches = 1.0;
		/** The share of farmsteads roofed in Tile (the rest in Thatch). */
		double FarmTile = 0.7;
		Colour Tile{ 126, 70, 56 }, Thatch{ 104, 86, 70 };
		/** A village's three roofs (the first most often). */
		Colour Roofs[3] = { { 102, 76, 64 }, { 94, 84, 72 }, { 86, 84, 86 } };
		/** The farm track on a block's border, a ride through the forest, a ditch on a border (in a meadow, its own), the
		 * water in a meadow's ditches, a farmstead's yard, a country road, a river's water. */
		Colour Track{ 140, 130, 108 }, Ride{ 104, 100, 86 }, Ditch{ 70, 76, 64 }, MeadowDitch{ 58, 72, 70 }, MeadowWater{ 116, 126, 132 };
		Colour Yard{ 112, 104, 92 }, Lane{ 136, 128, 114 }, River{ 50, 60, 66 };
		/** The sea offshore and over the shallows, the flats at the water's edge, the strip of shore on the land. */
		Colour SeaDeep{ 40, 62, 76 }, SeaShallow{ 70, 88, 88 }, Flats{ 126, 120, 104 }, Shore{ 132, 126, 104 };
		/** The plain board's sheets (AAirBattle::LayGround): the sea past the board and the land under the pictures. */
		Colour SeaSheet{ 38, 62, 78 }, LandSheet{ 92, 98, 70 };
	};

	/** What is chosen for a place and a month. */
	struct Ground
	{
		Climate C = Climate::North;
		bool bKnown = false;   // the place was given (a latitude and a longitude)
		bool bSouth = false;   // south of the equator: the season is the northern month six away
		int Month = 6;         // the month asked (1 to 12)
		int SeasonMonth = 6;   // the month whose season is painted
		Season S;
		Lay L;
	};

	/** The climate at a place, degrees north and east; North where either is not a number. */
	Climate ClimateOf(double Latitude, double Longitude);
	/** The month whose season is painted (1 to 12): the month itself in the north, the one six away in the south. */
	int SeasonMonthOf(double Latitude, int Month);
	/** A climate's four seasons, winter (December to February) first, as the north has them. */
	const Paint* FourOf(Climate C);
	/** A climate's lie and steady paints. */
	Lay LayOf(Climate C);
	/** A month's season from four (each held most of its three months, turning to the next in its last). */
	Season Blend(const Paint* Four, int Month);
	/** The whole choice: the climate, the season's month, the season's paint and the lie. */
	Ground Choose(double Latitude, double Longitude, int Month);
	/** For the log: "rice country with a winter, December (painted as December)". */
	std::string Line(const Ground& G);
}
