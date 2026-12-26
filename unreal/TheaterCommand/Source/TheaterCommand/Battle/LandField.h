#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

/**
 * The ground of a land battle in 3D, built from the rules' field, in plain C++ so that the cloud test draws exactly
 * what the game lays (Brian, 21 November 2026: ground battles as intense as the air battles, "as if I'm watching
 * Saving Private Ryan", a feeling only; the first is the Normandy dry run, July 1944, Americans with Shermans against
 * a German line with Tigers in the hedgerows before a stone village).
 *
 * The camera often sits at a soldier's eye, 1.6 to 2 m up, with a hedgerow bank, a wall corner or a wreck near in
 * frame, so the ground must hold up from a few metres; and it must run on into haze to a natural horizon with no edge
 * (the art director's field look and grit direction: 2 to 4 km sight on land). What is laid, from the rules' cells:
 * - the height: the 25 m cells' heights smoothed (bicubic), a gentle undulation of a few tenths of a metre, the
 *   ploughed lands of the corn fields, and sunken lanes 0.6 to 1.4 m below the fields along the rules' roads, with
 *   wheel ruts;
 * - the bocage: the open and field land cut into irregular parcels of about 80 to 200 m whose edges follow the rules'
 *   cells where field meets pasture, woods or road, each lined with a hedgerow: an earth bank 1 to 1.5 m high and 2 to
 *   3 m wide at the foot, dense shrubs on it and every so often a tall oak, elm, ash or pollard, a field gate in most
 *   parcels, and the lanes between banks;
 * - woods of mixed broadleaf with undergrowth at their edges;
 * - the village round the rules' town: houses and farmsteads of grey-cream limestone with steep slate or tile roofs,
 *   a church with a tower and spire, yard walls, orchards, a few houses already shell-damaged;
 * - beyond the field, the same bocage for 250 m in full, then farmland, hedges as low ridges with tree crowns on them, and woods as canopy out
 *   to 5 km past the field's edges, under the haze.
 *
 * Everything is in the field's frame: metres, x east, y north, z up, the origin at the field's south-west corner
 * (the rules' row 0 is the south edge; the attack comes from the south). Colours are 8-bit sRGB vertex colours for the
 * game's M_MapSurface (sRGB FColor bytes, made linear in the material); the battle camera's grade desaturates them,
 * so they are painted as the eye sees July, not pre-greyed. Every colour is the art director's to check.
 *
 * How the game uses it: build one Ground from the field (well under two seconds, on any thread); draw the Tiles and
 * the Ring (each tile its Near or Far level by distance, and its Built mesh); draw each base mesh instanced at its
 * Instances (Near close, Far beyond FarFrom); each frame ask Clutter for the squares round the eye; and stand men,
 * tanks, guns and shell bursts on At(), which is the surface drawn, banks and lanes included.
 */
namespace LandTrench
{
	class Works;
}

namespace LandField
{
	/** A vertex colour: 8-bit sRGB. */
	struct Rgb8
	{
		uint8_t R = 128, G = 128, B = 128;
	};

	/**
	 * The open steppe (Brian, 22 November 2026: "a battle in an open field so we can see them battle more clearly";
	 * Prokhorovka, July 1943), as the recording's field.steppe lays it over the rules' plains: the collective farms' great
	 * fields of wheat and rye, pasture and fallow, a balka (a dry gully) in from a flank, a railway on its bank, the
	 * state farm's whitewashed cottages. Where it is given (On), the ground is laid as the steppe (Battle/LandSteppe)
	 * and not as the bocage: no hedgerows, no sunken lanes, the east kit's cottages, fences, wells and telegraph poles.
	 */
	struct SteppeLay
	{
		bool bOn = false;
		/** The farms' fields: a point turned by -Turn about (CX, CY) into (U, V) falls in a column of Xs and a row of Ys
		 * moved north by the column's Shift (so the fields of one column do not line up with the next's, as the farms' do
		 * not; none given, none); Patch is each field's crop, row by row (Ys), Xs.size() - 1 to a row: 1 wheat, 2 rye,
		 * 3 pasture, 4 fallow. */
		double Turn = 0.0, CX = 0.0, CY = 0.0;
		std::vector<double> Xs, Ys, Shift;
		std::vector<uint8_t> Patch;
		/** Each rules cell's crop (row by row, as Field::Ground): 0 where it is not a crop (a road, the farm, the gully). */
		std::vector<uint8_t> Crop;
		/** The balka's middle line (metres, from its mouth at the field's edge to its head) and how deep its mouth is. */
		std::vector<std::pair<double, double>> Balka;
		double BalkaDeep = 0.0;
		/** The railway's line (south to north, on past the field's ends) and the height of its bank. */
		std::vector<std::pair<double, double>> Rail;
		double RailBank = 0.0;
		/** The rise the defence holds: its top, how far its slopes run, how high (the rules' heights carry it already). */
		double HillX = 0.0, HillY = 0.0, HillR = 0.0, HillRise = 0.0;
		/** The east kit's models (battle-models/east, Content/Models/East: Khata, BurntChimney, TelegraphPole, WattleFence,
		 * WellSweep, Haystack, Birch), by name: each file's text, read by the caller. A model not given is drawn plainly. */
		std::map<std::string, std::string> Kit;
	};

	/** The rules' field, as the recording or the bridge gives it (field.*). */
	struct Field
	{
		int Cols = 0, Rows = 0;
		double Cell = 25.0;
		/** field.grounds: the names the cells index (open, field, woods, rough, marsh, water, road, bridge, buildings ...). */
		std::vector<std::string> Grounds;
		/** field.ground and field.height, row 0 the south edge: index Row * Cols + Col. */
		std::vector<int> Ground;
		std::vector<double> Height;
		/** field.storeys where given (0 where none), else empty. */
		std::vector<int> Storeys;
		/** field.town, where there is one. */
		bool bTown = false;
		double TownX = 0.0, TownY = 0.0, TownR = 0.0;
		/** field.place.terrain (plains, forest, hills, mountain, marsh, urban, desert ...). */
		std::string Terrain = "plains";
		int Month = 7;
		/** The campaign's weather word over the place (LandFeed::Recording::WeatherWord: "clear", "rain", "snow", "mud"),
		 * empty where none. "mud" (the thaw, the autumn rains): open ground's effects word is "mud", not "earth" (the
		 * holes' soil, the tracks' torn ruts, the rounds' thrown mud); snow lying, sand and rock keep their own. */
		std::string Weather;
		/** Rain falling over this battle (release 2, the look bible's G10: LandWeather::RainOnField, the battle's own
		 * weather, behind "-TheaterLandFalling"): the open ground's wetness, 0 to 1. Above 0, open earth is the thaw's
		 * mud for the effects (the holes' soil, the ruts, a deep hole's water) and the ground is drawn wet (Wetted:
		 * darker, and water standing in its hollows); none where snow lies (0.3 and more: what falls there is snow).
		 * 0: dry, as before. The cloud test's LAND_FIELD_RAIN. */
		double Rain = 0.0;
		uint64_t Seed = 1;
		/** The open steppe, where the recording lays it (Steppe.bOn); else the bocage. */
		SteppeLay Steppe;
		/**
		 * The look of the land where it is neither the bocage nor the steppe (LandScape: the desert, the Mediterranean, the
		 * jungle and the islands, the open farmland, and snow over any of them). Look: the recording's word (field.look:
		 * "bocage", "desert", "med", "jungle", "island", "farmland"), empty to pick it from the place (Lat, Lon: sky.latLon)
		 * and the terrain; Snow: the snow lying, 0 to 1 (field.snow), less than 0 to pick it from the place and the month.
		 * Kit: the region's battle models (Content/Models/<its folder>), each file's text by its name, read by the caller.
		 */
		std::string Look;
		double Lat = 49.0, Lon = 0.0;
		double Snow = -1.0;
		std::map<std::string, std::string> Kit;
		/**
		 * The looks on trial (release 2), each behind its switch until the art director passes it and the Mac holds its
		 * frame rate: words between commas ("houses": the bocage's farmhouses, barns and byres built to the vehicles' detail, LandHouse, kit
		 * models drawn by level in place of their plain built boxes; "church": a church in the farmland's villages; "walltop": Italy's walls
		 * broken along their tops; "spruce": the winter spruce dark from above; "edge": the woods beyond the field held
		 * back from its edge along a wandering line; "kunai": a plume on one kunai clump in six; "openroads": in open country a road
		 * runs on through the field works that lie across it, and bends over the steppe in place of jogging from square to square; "wet": the thaw's wet ground where Weather lays the mud; "worn" and "captured": LandMen's uniforms that age and LandKit's captured kit, set by LandBattle; "runs": LandMen's run styles, each man his own runner; "city": LandScape's ruined city look where the rules laid a town or a city with streets; "ruinash": the steppe's burnt-out cottages on burnt ground laid for each; "worndown": the cattle's paths worn into the ground's own mesh, not laid on it in pieces; "rollingground": gentle rises and dips over the fields), or "all". The game's "-TheaterLandTrial=", the cloud test's LAND_FIELD_TRIAL. Empty:
		 * every ground as passed.
		 */
		std::string Trial;
		/** The hands that make the ground (tc.Speed.QuickField, set by LandBattle): given a number of pieces that have nothing
		 * to do with one another and what makes one of them, it makes them all, on any cores and in any order, and comes back
		 * when the last is done. None: one after another. The ground is the same either way, to the bit (the cloud test's
		 * LAND_FIELD_HANDS). */
		std::function<void(int Count, const std::function<void(int)>& Make)> Share;
		/** The rivers' water drawn at the rules' own level, sea level less 2 m, as before release 1.5's mend (a deep cut
		 * through hills); else 2 m under its lowest bank near by ("-TheaterLandOldRiverBed"). */
		bool bOldRiverBed = false;
		bool Tried(const std::string& Word) const
		{
			if (Trial == "all") return true;
			for (size_t P = 0; P <= Trial.size();)
			{
				size_t E = Trial.find(',', P);
				if (E == std::string::npos) E = Trial.size();
				if (Trial.compare(P, E - P, Word) == 0) return true;
				P = E + 1;
			}
			return false;
		}

		/** The game has no material for the boughs' picture (M_LandBoughs not built): the trees and hedges as they were before
		 * the trial "leaftrees", also where it is asked for. */
		bool bNoBoughs = false;
		/** The ground's surface has no rows to draw (M_LandFields is missing): the fields painted as before "fieldrows". */
		bool bNoRows = false;
		/** The buildings' surface cannot tell stone from slate (M_LandWall is missing): built and painted as before "wallwork". */
		bool bNoWalls = false;
		/** The game has no material for the grass's picture (M_LandGrass not built): the grass and the corn as they were
		 * before the trial "thickgrass", also where it is asked for. */
		bool bNoGrass = false;
		/** A recorded battle, whose men know no trenches: none are dug, also where the trial "trenches" is asked for. */
		bool bNoTrenches = false;
		/** The game has no material for the rivers' water (M_LandRiver not built): a river stays painted on the ground, also
		 * where the trial "riverwater" is asked for, and the rice fields' water likewise ("rice"). */
		bool bNoRiver = false;
		/** Whether the grass and the corn are LandGrass's slabs of the field (the trial "thickgrass"). */
		bool ThickGrass() const { return !Trial.empty() && Tried("thickgrass") && !bNoGrass; }
		/** Whether the ground's own surface draws how the fields lie (Ground::MapFields; the trial "fieldrows"). */
		bool FieldRows() const { return !Trial.empty() && Tried("fieldrows") && !bNoRows; }
		/** Whether a tree past the reach of its crown stands there still, as LandTree::FarCrown (the trial "farcrowns"). */
		bool FarCrowns() const { return !Trial.empty() && Tried("farcrowns"); }
		/** Whether the trees and hedges are the ones grown leaf by leaf (LandTree; the trial "leaftrees"). */
		bool LeafTrees() const { return !Trial.empty() && Tried("leaftrees") && !bNoBoughs; }
		/** The game has no material for the barks (M_LandBark not built): the trees' wood in plain paint, as before the trial
		 * "filmtrees", also where it is asked for. */
		bool bNoRinds = false;
		/** Whether those trees wear their bark (LandTree::Rind; the trial "filmtrees"). */
		bool FilmTrees() const { return LeafTrees() && Tried("filmtrees") && !bNoRinds; }

		/**
		 * Where men and vehicles go, if known (a recording's men tracks, each man's kept points): a hedge they cross is
		 * opened there, as wide as HalfWidth either side plus half a metre, and nothing is built or planted on them. Leave
		 * empty for a battle not yet fought.
		 */
		struct Way
		{
			std::vector<std::pair<double, double>> Points;
			double HalfWidth = 1.0;
			/** The recording's track it is (LandFeed::Recording::Tracks' index; -1 where none): for Crossings. */
			int Track = -1;
		};
		std::vector<Way> Ways;

		/**
		 * The hedge cutters' cuts (release 2; Brian, 22 November 14:19Z: bladed Shermans punch a gap through a hedgerow
		 * where the player picks): the gap's middle on the bank's line and its width, bank end to bank end. The hedge is
		 * laid whole there (no way through it opened, no tree in the gap, its shrubs planted as anywhere), so the scene
		 * tears it open when she bursts through (LandCrater::Field::AddBreach). None: the bocage as before.
		 */
		struct Cut
		{
			double X = 0.0, Y = 0.0, Width = 4.0;
		};
		std::vector<Cut> Cuts;

		double Width() const { return Cols * Cell; }
		double Depth() const { return Rows * Cell; }
	};

	/** What lies in rows on a field, for the ground seen from above (Ground::MapFields). */
	enum class Lies : uint8_t
	{
		None,
		/** Corn standing in its drill rows. */
		Standing,
		/** Stubble in the cutter's swaths. */
		Swaths,
		/** Ploughed land in its furrows. */
		Ploughed,
		/** Beet, potatoes, beans, maize: plants in rows a stride apart. */
		Planted,
		/** A city's street in its setts, and the flags beside it (Region::PavedAt). */
		Paved,
		/** A meadow mown some weeks ago: of its swaths a breath is left. */
		Mown,
		/** Beet that stands there itself round the eye (the trial "beetrows"): under it the hoed soil, past it its leaves. */
		Beet
	};

	/**
	 * A garden's bed, where the fields' map keeps a lane's half width: dug to its edge, with a trodden path round it that
	 * says what lies beside it too, where a field ends in a strip of rank grass.
	 */
	inline constexpr int BedMark = 31;

	/** What lies over a whole land, drawn over it as seen from above (Ground::MapFields). */
	enum class LiesOver : uint8_t
	{
		Nothing,
		/** Snow the wind has worked; the field under it shows where it lies thin. */
		Snow,
		/** The desert's sand, blown over its gravel. */
		Sand,
		/** Scrub, standing in patches on open ground. */
		Growth,
		/** The dry steppe's grass, in drifts on its bare ground, with low bushes between. */
		Grass,
		/** The tropics' grass as high as a man, green growth coming up where it stands thin. */
		Tall,
		/** A meadow's tussocks: the rank grass and weeds that the cattle leave. */
		Tussocks
	};

	/** What is drawn at a place (finer than the rules' cell). */
	enum class Drawn : uint8_t
	{
		Pasture,
		Crop,
		Woods,
		Rough,
		Works,
		Village, // gardens, yards and orchards round the houses
		Yard,    // a farmstead's yard
		Lane,    // a sunken lane's floor and walls
		Bank,    // a hedgerow's bank
		Floor,   // inside a house (its ground floor)
		Wall,    // on a stone wall's line (the ground at its foot)
		Water,
		Marsh,
		Beyond   // past the field's laid bocage: the far farmland
	};

	/** The ground at a place, as drawn. */
	struct Surface
	{
		double Z = 0.0;
		/** The surface's normal (unit, up-facing). */
		double NX = 0.0, NY = 0.0, NZ = 1.0;
		/** The rules' cell under the place: an index into Field::Grounds (the nearest cell beyond the field). */
		int Ground = 0;
		/**
		 * The effects kit's ground word for this place, from the rules' cell as section 7 of the land hand-off asks:
		 * "earth", "town", "woods", "water", "mud", "sand" (desert terrain), "rock" (the rules' rock, a region's rough
		 * where it is stone) or "snow" (never from the rules: the 3D lays winter itself). A static string.
		 */
		const char* Fx = "earth";
		Drawn What = Drawn::Pasture;
	};

	/** What a point of a building, a wall or a bridge is made of (release 2, "wallwork"): LandWallInk.inl's Code, (8 x what
	 * + 4), as Mesh's Marks carry it. */
	enum Stuff : uint8_t
	{
		OfDaub = 4,       // daub, plaster or render, limewashed
		OfFieldstone = 12, // stones as found, in uneven courses
		OfBlocks = 20,    // squared blocks: a bridge, a church
		OfBrick = 28,
		OfSlate = 36,
		OfTile = 44,
		OfThatch = 52,
		OfBoards = 60, // side by side, up the wall or the slope
		OfChar = 68,
		OfRubble = 76, // broken stuff: a lump, a broken wall's core
		OfSetts = 84,
		OfSlabs = 92, // cut stone in a row: a coping
		OfWood = 100, // one plank, one beam: its grain and no joints
		OfSacking = 108,
		OfHewn = 116, // one cut stone
		OfRender = 124, // lime render over masonry, or plaster inside
		OfBeam = 132, // wood that lies level along its wall: a joist, a log, a fascia
		OfLoose = 140, // ash, dust, dug earth: a few stones in it
		OfWattle = 148, // rods woven in and out of stakes, seen from afar
		OfNone = 255
	};

	/** A mesh as the game's procedural mesh takes it. Triangles wind counter-clockwise seen from their front. */
	struct Mesh
	{
		std::vector<float> Positions; // x, y, z a point, metres
		std::vector<float> Normals;   // x, y, z a point, unit
		std::vector<Rgb8> Colours;    // a point
		/** u, v a point, on the leaves' picture (T_LandLeaves): a leaf card mesh's only; empty on every other. */
		std::vector<float> Uvs;
		/** What mark lies there, a point (LandTrackInk.inl's Code, 255 none), with its place on it in Uvs: the vehicles' marks'
		 * (LandCrater's Ruts, with "trackprints"). Or, with no Uvs, what a building's point is made of (Stuff): a tile's Built
		 * with "wallwork". Empty on every other. */
		std::vector<uint8_t> Marks;
		std::vector<uint32_t> Triangles;

		size_t Points() const { return Colours.size(); }
		size_t Tris() const { return Triangles.size() / 3; }
		bool Empty() const { return Triangles.empty(); }
	};

	/**
	 * A square of ground for culling. The field's tiles are 250 m and also cover a 250 m band round the field (the
	 * bocage laid in full beyond its edges, so a camera at the edge sees no change of ground); the ring's are oblongs
	 * of about 1 km, their ground 12.5 m apart near the field and 25, 50 and 100 m farther out.
	 */
	struct Tile
	{
		double X0 = 0.0, Y0 = 0.0, X1 = 0.0, Y1 = 0.0;
		/** Lowest and highest point of all three meshes (for the bounds). */
		float ZMin = 0.0f, ZMax = 0.0f;
		/**
		 * Near: the ground (about 4.2 m apart in the field, 8.3 m in the band round it), the sunken lanes and
		 * the hedge banks swept at their own points. The ring's tiles have only this level.
		 */
		Mesh Near;
		/** Far: the ground about 16.7 m apart, its colours averaged from the near ground's, the banks as simple ridges. */
		Mesh Far;
		/** The houses, church, barns and stone walls standing on this tile, drawn at any distance unless it has a BuiltFar. */
		Mesh Built;
		/** Where a region's field walls stand close (Italy's have half a million triangles between them), and where a trench has
		 * its sandbags: the same with each wall and each bag drawn plainly, for the eye that is BuiltFrom metres and more away.
		 * Empty on every other tile. */
		Mesh BuiltFar;
		static constexpr double BuiltFrom = 300.0;
		/** The metres between the near level's ground points (for choosing a level). */
		double Spacing = 0.0;
	};

	/** The repeated things, drawn instanced. Clutter bases are placed only by Clutter(). */
	enum class Base : uint8_t
	{
		ShrubA,  // hedge shrubs: hawthorn and blackthorn, dark
		ShrubB,  // hazel and field maple, lighter and rounder
		ShrubC,  // holly and elder, tall and loose
		Bramble, // low undergrowth at wood edges and under the hedges
		Oak,
		Elm,
		Ash,
		Beech,
		Pollard, // a pollarded oak or ash of the hedgerows: a thick stub and a bushy head
		Apple,
		Gate,    // a five-bar field gate on its post
		Well,
		Cart,
		// the steppe's, from the east kit (SteppeLay::Kit)
		Khata,    // a whitewashed cottage under thatch
		Chimney,  // a burnt cottage: its stove and chimney standing in the ash
		Pole,     // a telegraph pole
		Wattle,   // a length of woven wattle fence
		Sweep,    // a well sweep
		Haystack,
		Birch,
		// a region's kit (LandScape: the Mediterranean's olives and farmhouses, the desert's flat-roofed houses and scrub,
		// the jungle's trees and stilt houses, ...): each slot the model its region names (Region::KitName), read from
		// Field::Kit; none where the ground has no region
		Kit0,
		Kit1,
		Kit2,
		Kit3,
		Kit4,
		Kit5,
		Kit6,
		Kit7,
		Kit8,
		Kit9,
		Kit10,
		Kit11,
		Kit12,
		Kit13,
		Kit14,
		Kit15,
		Kit16,
		Kit17,
		Kit18,
		Kit19,
		Kit20,
		Kit21,
		Kit22,
		Kit23,
		Kit24,
		Kit25,
		Kit26,
		Kit27,
		Kit28,
		Kit29,
		Kit30,
		Kit31,
		Kit32,
		Kit33,
		Kit34,
		Kit35,
		Kit36,
		Kit37,
		Kit38,
		Kit39,
		Kit40,
		Kit41,
		Kit42,
		Kit43,
		Kit44,
		Kit45,
		Kit46,
		Kit47,
		Kit48,
		Kit49,
		Kit50,
		Kit51,
		Kit52,
		Kit53,
		Kit54,
		Kit55,
		Kit56,
		Kit57,
		Kit58,
		Kit59,
		Kit60,
		Kit61,
		Kit62,
		Kit63,   // (the last kit slot: KitSlots in all, one after another from Kit0, before Haycock and the clutter; a region
		         // names Kit0 to Kit19, the bocage's houses built to the vehicles' detail (the trial "houses") take any of them)
		Haycock, // a mown meadow's hay forked into cocks to make, 1.2 to 1.6 m, in loose rows (the bocage's July)
		Tuft,    // clutter: grass tuft (every base from here on is clutter, laid round the eye)
		TallGrass,
		Wheat,   // standing ripe corn, a clump of stalks
		Poppies,
		Flowers, // white and yellow (ox-eye, buttercup)
		Stone,
		Fern,
		Stubble, // clutter: a cut field's straw stubble in its drill rows, a few straws lying loose
		Sward,   // clutter: the short grass itself, close round the eye, in the ground's own colour (its tint)
		Trodden, // clutter: a piece of a cow path's bare trodden earth, laid end to end along the path
		Stalks,  // clutter: standing corn stalk by stalk, with its leaves and its ears, laid where Wheat is and drawn
		         // only within a few metres of the lens (the art director's cut 4, fix 4), the Wheat there cleared
		Rosette, // clutter: a broad-leaved dock and a plantain or two lying close to the ground, in the open grass (the
		         // bracken keeps to the banks: the art director's cut 5 note)
		Reed,    // clutter: a clump of reeds, 1.7 to 2.3 m, a bulrush among them, along a river's edge (the trial
		         // "riverwater"; no mesh on a field without its water)
		Beet,    // clutter: a metre of a beet row, three plants (the trial "beetrows"; no mesh without it)
		// clutter of a region's own (LandScape: the desert's pebbles and camel thorn, the jungle's leaf litter ...), its
		// mesh the region's (Region::ClutterMesh); none where the ground has no region
		Clut0,
		Clut1,
		Clut2,
		Clut3,
		Clut4,
		Clut5,
		// (a city's own, on trial "outskirts", where the country round it fills the six before)
		Clut6,
		Clut7,
		Clut8,
		Clut9,
		Clut10,
		Clut11,
		Clut12,
		Clut13,
		Clut14,
		Count
	};
	/** The kit's slots, Kit0 to Kit63 one after another (a region names its slot K as Kit0 + K, from its first twenty; the
	 * bocage's farmhouses, barns, byres, church and village houses built to the vehicles' detail, the trial "houses", one a
	 * slot, from the first). */
	constexpr int KitSlots = 64;
	static_assert(static_cast<int>(Base::Kit0) + KitSlots == static_cast<int>(Base::Haycock), "the kit's slots run on from Kit0 to the haycock");
	/** The tallest a region's low kit stands, metres (Region::KitLow: a balk's ridge, a bund): a man steps over it and a
	 * tank rolls over it, so it may lie across a recorded men's way. */
	constexpr double LowKitHigh = 0.25;

	struct BaseMesh
	{
		std::string Name;
		/** Near the eye, and beyond FarFrom metres (where Far is empty, draw nothing beyond it). */
		Mesh Near, Far;
		/**
		 * A hedge shrub's or a tree's leaves near the eye, as the game draws them over Near: Cards, flat cards that carry
		 * the leaves' picture (cut out by its alpha, both sides lit; M_LandLeaves), or, where the game has no such
		 * material, Sprigs, small solid clusters of leaves in their places. Empty for every other base.
		 */
		Mesh Cards, Sprigs;
		/**
		 * A tree or a shrub grown by LandTree (release 2, the trial "leaftrees"): its leaves on cards at every level.
		 * FarCards lie over Far; Crown and CrownCards are its furthest level, in place of CrownOf's ball. bBoughs: all its
		 * cards carry the boughs' picture (T_LandBoughs, M_LandBoughs), not the leaves' (T_LandLeaves). Empty, and
		 * false, for every other base.
		 */
		Mesh FarCards, Crown, CrownCards;
		/** A house (Draw::House) with a Crown wears it from here on, metres: a city's 13,000 buildings, whose plain level
		 * keeps every window (LandCity, the trial "cityfar"). */
		static constexpr double BlocksFrom = 700.0;
		bool bBoughs = false;
		/** Its wood near the eye wears its bark, and the dark within it dead twigs (release 2, the trial "filmtrees"): Near's
		 * Uvs are its places on the barks' picture (LandTree::RindStep; T_LandBark, M_LandBark). Set before it is grown. */
		bool bRinds = false;
		/** A clump of grass or corn of LandGrass's (release 2, the trial "thickgrass"): its cards carry the grass's picture
		 * (T_LandGrass, M_LandGrass). */
		bool bGrass = false;
		float FarFrom = 100.0f;
		/** The base's size as built (before an instance's scale): radius round its origin and height. */
		float Radius = 1.0f, Height = 1.0f;
		/** A region's kit slot: how it stands for the men's and the camera's sight (LandSight), as shares of its built
		 * size (Mid and Half of its height, Across of its radius) and its trunk in metres; bSight false: seen through. */
		bool bSight = false;
		float SightMid = 0.5f, SightHalf = 0.5f, SightAcross = 0.8f, SightTrunk = 0.0f;
		/** A region's kit or clutter slot: how it is painted (0 solid, as a house or a rock; 1 leaves, the light through
		 * them; 2 blades, grass and thin stems). The bocage's own bases are painted by their kind. */
		uint8_t Paint = 0;
		/** A region's kit slot: a tree. The game draws it far off as a crown of some 40 triangles with no shadow and not
		 * past its trees' reach (GS9), as the bocage's own trees; the region sets it in KitLook. */
		bool bTree = false;
		/** A region's kit slot: its middle level where its file has one, drawn from MidFrom metres (GS9; empty: none). */
		Mesh Mid;
		float MidFrom = 60.0f;
		/**
		 * A region's kit slot: its class for the game's far draw (GS9 by class, the frame budget of 22 November,
		 * production/theatre-budgets-1122): Tree as bTree (plain, then a crown, none past the trees' reach); Shrub, a
		 * bush or a small rock (plain from the shrubs' distance, its shadow to 250 m, none past the shrubs' reach); Big,
		 * an outcrop, a pole, a stack or a tower (plain and culled at the trees' distances, no shadow past the crowns');
		 * House, a building (plain from 300 m, never culled, its shadow to 1,200 m). Thing: as before. LandField sets one
		 * from the slot's use and size where the region's KitLook leaves it Thing.
		 */
		enum class Draw : uint8_t
		{
			Thing,
			Tree,
			Shrub,
			Big,
			House
		};
		Draw Class = Draw::Thing;
	};

	/**
	 * A tree far off in some 40 triangles (the battle-scale plan's GS9): its trunk a three-sided post and its crown a
	 * six-sided ball, sized and coloured from From's points (the crown its leafy points, green over red; if none, those
	 * above a third of its height), the ball's underside darker since it is drawn with no shadow of its own. Empty if
	 * From is. The same axes, origin and winding as the field's own meshes.
	 */
	Mesh CrownOf(const Mesh& From);

	/**
	 * One instance: the base mesh scaled (X and Y by Scale, Z by ScaleZ), turned Yaw radians counter-clockwise about
	 * z (seen from above, from +x toward +y), its origin at X, Y, Z. Tint multiplies the base's colours (Tint / 128:
	 * 128 is as built) where the material can take a per-instance colour; the bases already vary among themselves.
	 */
	struct Placed
	{
		Base Kind = Base::ShrubA;
		float X = 0.0f, Y = 0.0f, Z = 0.0f;
		float Yaw = 0.0f, Scale = 1.0f, ScaleZ = 1.0f;
		Rgb8 Tint;
		/** How the thing leans with the ground under it (Ground::Clutter): the fall it takes on, metres a metre toward east
		 * and north. 0, 0: upright, as everything but the small growth on a slope. */
		float LeanX = 0.0f, LeanY = 0.0f;
	};

	/** The turn that lays a thing's own up along the ground's normal where the ground climbs LeanX and LeanY metres a metre
	 * (after its yaw): row by row, for the tools that draw without the engine; the game asks FQuat for the same. */
	inline void LeanTurn(double LeanX, double LeanY, double (&R)[9])
	{
		const double Len = std::sqrt(1.0 + LeanX * LeanX + LeanY * LeanY), Nx = -LeanX / Len, Ny = -LeanY / Len, Nz = 1.0 / Len, K = 1.0 / (1.0 + Nz);
		const double Of[9] = { 1.0 - K * Nx * Nx, -K * Nx * Ny, Nx, -K * Nx * Ny, 1.0 - K * Ny * Ny, Ny, -Nx, -Ny, Nz };
		std::copy(std::begin(Of), std::end(Of), std::begin(R));
	}

	/** A region's kit house's footing (Ground::Footings): the stone under its walls from the lowest ground beneath its
	 * footprint up to its floor, so a house on a slope stands on the ground all round; its middle, its turn (as its
	 * model's), half its length and depth, its foot and top (metres). */
	struct Footing
	{
		double X = 0.0, Y = 0.0, Yaw = 0.0, HalfL = 0.0, HalfD = 0.0, Foot = 0.0, Top = 0.0;
	};

	/** A hedgerow's line as laid (for tests, pictures and maps). Kind: 0 hedgerow, 1 lane-side bank, 2 wood edge, 3 garden hedge, 4 stone wall, 5 far strip. */
	struct HedgeLine
	{
		std::vector<std::pair<double, double>> Points;
		int Kind = 0;
	};

	/** A building's footing as laid (for maps): its middle in metres from the field's south-west corner, the heading of its
	 * long side (Yaw, radians from east) and its length along it and depth across it, metres. */
	struct HouseFoot
	{
		double X = 0.0, Y = 0.0, Yaw = 0.0, Long = 0.0, Deep = 0.0;
	};

	/** A way through a hedgerow or a lane's bank: a field's gateway (its gate open or shut) or a breach blown through it
	 * where the recording's men went over in numbers, bank and all. Metres from the field's south-west corner; Yaw the
	 * hedge's own heading there (radians from east); Width the gap's, from bank end to bank end. */
	struct HedgeOpening
	{
		double X = 0.0, Y = 0.0, Yaw = 0.0, Width = 0.0;
		int Kind = 0;   // 0 a gateway, 1 a breach
		int Men = 0;    // a breach: the recording's men's crossings it gathers (those within 12.5 m of it)
	};

	/** Something solid a man cannot stand in, as laid: a house's, a barn's, a church's box (its middle, its turn as its
	 * model's, radians from east, its length along that and its depth across it), or a stone wall's, a box a run of its
	 * line (bWall: Long the run's, Deep the wall's thickness). Metres from the field's south-west corner. Handed to the
	 * rules with the hedges, so the drawn men (the drill) stand and walk clear of them (land fix 15 Dec, GROUND-5 and
	 * GROUND-13: men and gun crews were drawn inside houses and walls). */
	struct SolidBox
	{
		double X = 0.0, Y = 0.0, Yaw = 0.0, Long = 0.0, Deep = 0.0;
		bool bWall = false;
	};

	/** A bridge's deck as laid over the river (on trial "rivers"): its middle line from bank to bank, on dry ground 10 m
	 * back from the water at either end, and its half width between its parapets; bBlown where its middle span is gone.
	 * Metres from the field's south-west corner. Handed to the rules with the hedges, so the drawn vehicles (the drill)
	 * cross the river on it and nowhere else (Brian, 23 December 2026: "the tanks are driving in the water", "they
	 * should only go over bridges"): the rules know a bridge only as squares 25 m wide, three or four times the deck. */
	struct Deck
	{
		double AX = 0.0, AY = 0.0, BX = 0.0, BY = 0.0, Half = 0.0;
		bool bBlown = false;
	};

	/** A recorded vehicle's way through a hedge's bank, opened where the field was laid: the crossing's place, the
	 * hedge's heading there (radians from east), the gap opened (bank end to bank end), the hedge's kind (HedgeLine's),
	 * and the way (Field::Ways' index, and its Track) and how far along its points it crossed (K + T: between point K
	 * and K + 1, T of the way). For the hedge cutters' test switch: which of them a cutter might have made. */
	struct HedgeCrossing
	{
		double X = 0.0, Y = 0.0, Yaw = 0.0, Width = 0.0;
		int Kind = 0;
		int Way = -1, Track = -1;
		double Along = 0.0;
	};

	/** The nearest bank's middle line to a place: the point on it, its heading (radians from east), the bank's height
	 * there, and how far its foot reaches either side of the line (where it meets the field), metres; Kind as
	 * HedgeLine's. */
	struct BankPlace
	{
		double X = 0.0, Y = 0.0, Yaw = 0.0, Height = 0.0, Foot = 0.0;
		int Kind = 0;
	};

	/** What was laid and how long it took, for the log and the test. */
	struct Tally
	{
		int Parcels = 0;          // fields and pastures of the bocage (in the field and its band)
		double ParcelMean = 0.0;  // their mean size across, metres (square root of the mean area)
		int Lanes = 0;
		double LaneKm = 0.0;
		double HedgeKm = 0.0;     // banks and walls, after the gaps
		int Gates = 0;
		int Haycocks = 0;         // the mown meadows' cocks of hay
		int HayFields = 0, HayFieldsCocked = 0; // the mown meadows, and those with their hay in cocks
		double CowPathKm = 0.0;   // the cattle's paths along the pastures' hedges and out of their gateways
		int WayGaps = 0;          // hedges opened where the recording's vehicles cross them
		int Breaches = 0;         // hedgerows blown open where the recording's men went over them in numbers
		int Houses = 0;           // houses, barns and byres (the church counted apart)
		int HouseModels = 0;      // the farmhouses, barns, byres and church built to the vehicles' detail (the trial "houses"), and their kinds
		int HouseKinds = 0;
		int Damaged = 0;
		bool bChurch = false;
		int Farmsteads = 0;
		int Bridges = 0;          // the rules' bridges drawn as bridges (on trial "rivers")
		int Poles = 0;            // the steppe's telegraph poles
		double RailKm = 0.0;      // and its railway, laid
		size_t NearTris = 0, FarTris = 0, BuiltTris = 0, RingTris = 0;
		size_t Instances = 0;
		double CoreSeconds = 0.0; // heights, lanes, parcels, hedges, village, instances
		double MeshSeconds = 0.0; // the tiles and the ring
	};

	/** A mesh's colours for the painted surface (Ground::Unpaint), and what it had when they were worked out (Ground::UnpaintLaid). */
	struct ThinPaint
	{
		std::vector<Rgb8> Colours;
		std::vector<uint8_t> Whole;
		/** UnpaintLaid's: what the ground's own colour there is over its field's plain tone, two for each point (green, red;
		 * Ground::PaintOne's 128 is 0.5), 0 where nothing is painted. */
		std::vector<float> Lit;
		std::vector<float> At;
		std::vector<Rgb8> Was;
		/** Which of its points are burnt ground and not torn soil (the first, and the one after the last), said by whoever
		 * lays it before it is asked (LandCrater's BurntPoints); none: soil, all of it. */
		std::vector<std::pair<uint32_t, uint32_t>> Burnt;
	};

	class Ground
	{
	public:
		explicit Ground(const Field& F);
		~Ground();
		Ground(const Ground&) = delete;
		Ground& operator=(const Ground&) = delete;

		/** The surface drawn at a place: banks, lane floors and house floors included. Any thread: nothing is changed. */
		Surface At(double X, double Y) const;
		/** The drawn surface's height alone (At's Z), and what is drawn there when asked (At's What), without At's
		 * normal and effects word: a fifth of its cost, for the camera's many questions a frame. Any thread. */
		double HeightAt(double X, double Y, Drawn* OutWhat = nullptr) const;
		/** How deep a man standing at a place stands in the river (on trial "rivers": 0 out of the water and on a bridge's
		 * deck, to 0.95 m from 5 m in from its edge, smoothly; always 0 off), metres: the men's ground is this much under
		 * At's, so a man wading is drawn to his waist in the water. Any thread. */
		double WadeDepth(double X, double Y) const;
		/** The near ground's normal at a place as its mesh is lit there (its points' normals mixed across the triangle
		 * the place is in): for what is laid flat on it, a shell hole's thrown soil, a track's strip, to be lit alike.
		 * Under a bank or a house the ground's own, not theirs. Any thread. */
		void DrawnUp(double X, double Y, double& OutX, double& OutY, double& OutZ) const;
		/** How high the building at a place stands over its floor, metres: a city's street house as tall as its model, 7 to 22,
		 * a church's tower 20, any other house 7 (a cottage is less, and nothing looks over its roof from beside it); 0 where
		 * no house stands. For the cameras (LandSight, LandEye's World::Open): asked only where HeightAt says Floor. Any
		 * thread. */
		double HouseTopAt(double X, double Y) const;
		/** The near ground's height at a place as its mesh is drawn: the flat triangle the place is in, its corners some
		 * 4 m apart, not HeightAt's smooth height between them (they differ by a centimetre or two on a slope's bend).
		 * For what lies thin on the ground, a shell hole's thrown soil's edge, not to sink under it. The ground's own
		 * (no bank, no floor). Any thread. */
		double DrawnZ(double X, double Y) const;
		/** Whether a house's floor or a stone wall's line may be drawn at a place (the field's 2 m raster): where false,
		 * HeightAt never says Floor or Wall there. A few nanoseconds, so the camera's sight (LandSight) asks HeightAt
		 * only where it may. Any thread. */
		bool MayBeBuilt(double X, double Y) const;
		/** The ground's own colour at a place (8-bit sRGB), as the near ground's points are painted: for what is laid
		 * over it, a shell hole's thrown soil, to fade into it (a hole's edge was a hard olive outline on a pale field
		 * of stubble: the second cut's stills, 21 November). Any thread. */
		Rgb8 ColourAt(double X, double Y) const;
		/** The same as the surface draws it on the whole (FieldMap::Paint): under snow with the soil and the grass that show
		 * through it, and the mud the vehicles tore out. For what is as broad as the drawn shapes: a track's mark, or what
		 * light the field throws back. Elsewhere ColourAt. The first call under snow makes the fields' map. Any thread. */
		Rgb8 ShownAt(double X, double Y) const;
		/** What a city has laid over the ground there (LandScape::Region::PavedAt): nothing, a street's setts and flags, or the
		 * trodden grit, ash and broken brick of a yard behind its houses. Any thread. */
		enum class Town : uint8_t { None, Setts, Grit };
		Town TownAt(double X, double Y) const;
		/** The bare soil that lies open here, as ShownAt paints it: a lane, a village's or a yard's trodden earth, ploughed land.
		 * False (Out as it was) where grass, corn or leaves cover it, and under snow. For the dust a vehicle raises. Any thread. */
		bool SoilAt(double X, double Y, Rgb8& Out) const;
		/** Whether ripe or green corn stands here (wheat, barley, oats in a field's crop, not its stubble or a meadow's
		 * grass): where a tank's tracks lay it flat between them. Any thread. */
		bool CornAt(double X, double Y) const;
		/** What the field's owner has done with the land there: ploughed, planted in rows, corn standing, stubble (None: grass, a
		 * wood, a village, and beyond the field). As MapFields tells it. Any thread. */
		Lies LiesAt(double X, double Y) const;
		/** What lies over the whole land, as MapFields tells it (Grass: the dry steppe, its hay meadows as dry as the rest). Any thread. */
		LiesOver OverAll() const;

		/** The field's tiles (and its 250 m band), row by row from the south-west. */
		const std::vector<Tile>& Tiles() const;
		/** The far ring's tiles, out to 5 km beyond the field's edges. */
		const std::vector<Tile>& Ring() const;

		const BaseMesh& BaseOf(Base B) const;
		/** The region's step down the frame budget's ladder of nearer far-draw distances (0, GS9's own, to 4, the
		 * nearest: LandScape::Region::DrawStep); -1 where the ground has no region (the bocage and the steppe draw as
		 * they always have). */
		int DrawStep() const;
		/** Every instance of a base (none for the clutter bases: see Clutter). */
		const std::vector<Placed>& Instances(Base B) const;
		/** The kit houses' footings, drawn in the tiles' built meshes (Footing). */
		const std::vector<Footing>& Footings() const;

		/**
		 * The near clutter (grass tufts, tall grass, standing corn, poppies, flowers, stones, ferns) in a box: the same
		 * things every time for the same ground, laid by 8 m squares, so boxes that overlap agree. For the squares round
		 * the eye (some 40 to 80 m): about one thing a square metre in grass, two in standing corn.
		 */
		void Clutter(double X0, double Y0, double X1, double Y1, std::vector<Placed>& Out) const;
		/** What Clutter laid from From on in the 8 m square at X0, Y0 leans with the ground under it (Placed::LeanX, LeanY):
		 * set level on a hillside, a tuft half a metre wide had its uphill half in the earth and its other half in the air,
		 * and the slope showed rows of dark strips. */
		void LeanWithGround(double X0, double Y0, size_t From, std::vector<Placed>& Out) const;
		/** How high what grows at a place stands over the ground, metres: the tallest of the corn, the tall grass, the
		 * bracken, the reeds and a region's own maize, millet, rice and kunai within Half metres, from the same clutter
		 * the picture lays; 0 where nothing does. (The film camera: whether a man lying there can be seen.) */
		double GrowthAt(double X, double Y, double Half = 0.6) const;
		/**
		 * Where the cattle's paths are trodden bare in a box: a place every half metre along them, none where one is
		 * grassed over, none under snow. The same places whether the clutter lays their earth in pieces or the ground
		 * itself is worn along them (on trial, "worndown").
		 */
		void TroddenIn(double X0, double Y0, double X1, double Y1, std::vector<std::pair<double, double>>& Out) const;
		/**
		 * How the fields lie, for the ground's own surface to draw what the tiles' points are too far apart to hold (on
		 * trial, "fieldrows"): a picture over the field and its band, Metre metres a pixel, row 0 the south edge, four
		 * bytes a pixel. Red: the way the parcel's rows run, from east round to north, 256 to half a turn; where nothing
		 * lies in rows, how much of the ground stands under rank grass (0 to 15, times 16) and how much of that is pale
		 * with awns (0 to 15). Green: what
		 * lies in rows there (Lies, times 32) and, on a lane that wheels wear and on its verge, its half width in fifths
		 * of a metre (1 to 30); a garden's bed says BedMark there. Blue: metres from that lane's middle, 128 on it and 16 a metre, less on its one side and
		 * more on the other. Alpha: metres to the parcel's own edge, 16 a metre (in a strip field, to the strip's). Empty
		 * with the word off.
		 *
		 * On a city's street and up to 3 metres beside it (Lies::Paved; "wallwork" too): red the way its rows of setts run,
		 * green's lower five bits how dusty it lies (0 to 31), alpha metres in from its kerb, 128 on it and 16 a metre.
		 *
		 * Paint: the crops' own plain tones, a picture of the same points for the chip to read between (red, green, blue as a
		 * mesh's colours are; its smaller sizes after it, each half the last), so that a field ends where it ends: the tiles'
		 * own points are 4 metres apart near and 17 far off, and smeared one field into the next. A tile's colours are then
		 * what a place's differs from it (Unpaint). Its alpha is what lies over the land there (Over), 0 to 1: how much of
		 * what is under the snow shows, how far the desert's gravel is under sand, how much of the tropics is under tall grass;
		 * and where nothing does, how even it stands (1 a worked field, 0 a meadow).
		 */
		struct FieldMap
		{
			int W = 0, H = 0;
			double X0 = 0.0, Y0 = 0.0, Metre = 2.0;
			/** How green the strip beside a lane and down its middle grows (LandScape::Region::LaneGreen). */
			double LaneGreen = 1.0;
			LiesOver Over = LiesOver::Nothing;
			/** How much of the lie's soft patches (T_LandLie) this land's fields show: 1 the bocage's small ones; on great ones
			 * so much of it reads from the hill as a stained cloth. */
			double Lie = 1.0;
			std::vector<std::vector<uint8_t>> Paint;
			/** What lies over the land, for LandRowsChip.inl's Laid: the picture of it (Tools/land_look; null for none), the
			 * second ground's colour (Under, 0 to 1 as a mesh keeps its colours; the fourth 0 where that is the field's own
			 * tone: it is then the snow's) and How. */
			const char* OverPicture = nullptr;
			float Under[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			float How[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			std::vector<uint8_t> Px;
		};
		/** A colour as the whole land wears it (on trial "gritty", and in the rain): as it is where neither is. */
		Rgb8 Worn(const Rgb8& C) const;
		/** The byte a painted place's colour has where it is just as its field's plain tone (Unpaint). */
		static constexpr double PaintOne = 128.0;
		/** How many metres from the map's rim what lies over the land comes in (from RimFrom on, over RimOver more): beyond
		 * the map the tiles' own colours carry it. The surface reckons the same. */
		static constexpr double RimFrom = 4.0, RimOver = 60.0;
		/** (under snow made once and kept, for ShownAt) */
		FieldMap MapFields() const;
		/**
		 * A tile's mesh's colours for the painted surface (FieldMap::Paint): at each point what its colour is over its field's
		 * plain tone (128 as painted), and in Whole 0; or the colour itself and 255 where nothing is painted (a lane, a yard, a
		 * wood's floor). Apart: metres round a point its colour is the mean of (FarApart for a tile's far mesh, 0 for its near one).
		 */
		double FarApart(const Tile& T) const;
		void Unpaint(const Mesh& M, double Apart, std::vector<Rgb8>& Colours, std::vector<uint8_t>& Whole) const;
		/**
		 * The same for what the fight lays on the ground (a patch's shell holes, a track's marks): a point that has the
		 * ground's own colour is the ground there, tone, snow, sand and grass and all, and one of torn soil its own colour
		 * whole; between the two by how far its colour lies toward the soil's (Soil: what a shell throws out here). So a
		 * hole's thrown soil thins out into whatever lies there with no edge. OffX, OffY, OffZ: metres its points stand off the field's. Kept: the mesh's last answer; its first
		 * points that stand as they did are not asked again (a hole is added to a patch of many).
		 */
		void UnpaintLaid(const Mesh& M, const Rgb8& Soil, ThinPaint& Kept, double OffX = 0.0, double OffY = 0.0, double OffZ = 0.0) const;
		/**
		 * Burnt ground for the clutter (the scorch layer's, LandScorch): a round at X, Y in which the near clutter thins
		 * and dries. Within Core metres 3 things in 10 stay (the same ones each time, by each thing's own number); from
		 * there out to Outer metres more and more, all of them at Outer; the flowers go first; what stays is brought
		 * toward straw (about 150, 125, 80). Where rounds overlap the strongest counts, they do not multiply. With no
		 * round given the clutter is as it always was. Call it after the ground is built and before the clutter is first
		 * asked for, from one thread; a square already laid by its caller is not laid again by this.
		 */
		void AddBurn(double X, double Y, double Core, double Outer);

		/** The hedgerows' and walls' lines (tests, maps). */
		const std::vector<HedgeLine>& Hedges() const;
		/** The gateways and breaches through them. */
		const std::vector<HedgeOpening>& Openings() const;
		/** Every house, barn, byre and church part, then every stone wall's runs, as laid (SolidBox). */
		std::vector<SolidBox> Solids() const;
		/** The bridges' decks as laid (Deck); none off "rivers", where a bridge is a strip of the ground itself. */
		std::vector<Deck> Decks() const;
		/** The recorded vehicles' ways through the hedges, as opened (none where a cut stands: Field::Cuts). */
		const std::vector<HedgeCrossing>& Crossings() const;
		/** The nearest bank's middle line within Reach metres of a place (a hedgerow's, a lane's, a wood's edge or a
		 * garden's; not a wall): false where none is. Any thread. */
		bool NearestBank(double X, double Y, double Reach, BankPlace& Out) const;
		/** The banks' rise over the land at a place (0 off them): what a breach through a bank takes away. Any thread. */
		double BankRise(double X, double Y) const;
		/** The lanes' middle lines. */
		const std::vector<std::vector<std::pair<double, double>>>& Lanes() const;
		/** Every building the field laid a floor for (the village's houses, the church, the farmsteads' houses, barns and
		 * byres, the steppe's cottages and sheds): its footing, for maps (the replay map's small blocks). */
		std::vector<HouseFoot> HouseFeet() const;
		/** The parcel at a place (-1 where none: lanes, woods, beyond), for maps and tests. */
		int ParcelAt(double X, double Y) const;
		/** What a parcel grows, in a word ("wheat", "barley", "oats", "green wheat", "stubble", "roots", "grazed",
		 * "lush", "hay cut", "meadow", "rye", "steppe", "fallow"; "" for none), for tests and sheets. */
		std::string CropOfParcel(int Parcel) const;

		/** The rivers' water (on trial, "riverwater": LandRiver.h): its sheet, level, over the bed dug in the tiles; empty where
		 * no river runs. */
		const Mesh& WaterSheet() const;
		/**
		 * What the water's paint reads, two pictures of the river's part of the field, W by H pixels of Metre metres, their
		 * first pixel's outer corner at X0, Y0, four bytes a pixel, row 0 the south edge. Lies: R how far in from the
		 * water's edge (128 on it, 16 a metre, more in the water), G how high over the water what stands there reaches, B how
		 * high over it that begins (both 8 a metre: 0 for all that stands on the ground, more under a bridge's arch or a
		 * tree's crown; where nothing stands, G is 0 and B says instead how many metres round it nothing does, 2 a metre), A how deep the water is (100 a metre). Looks: the colour of what stands there, and in A how cut the
		 * bank is. Empty where no river runs and no rice field lies under water; Plots, how many of those do ("rice").
		 */
		struct RiverMap
		{
			int W = 0, H = 0, Plots = 0;
			double X0 = 0.0, Y0 = 0.0, Metre = 2.0, Tallest = 0.0; // (Tallest: how high over the water the tallest of G reaches)
			std::vector<uint8_t> Lies, Looks;
		};
		RiverMap MapRiver() const;

		/** The trenches of the dug-in line (on trial, "trenches": LandTrench.h), dug into the tiles' near meshes; null where
		 * none is dug. */
		const LandTrench::Works* Trenches() const;

		const Tally& Laid() const;
		/** The look laid (LandScape::NameOf: "bocage", "steppe", "desert", ...) and the snow lying on it (0 to 1). */
		const char* LookWord() const;
		/** The look whose air, sky and dust lie over the field: the look laid, but a city's on the sand or the dry steppe is its
		 * country's (Cairo stood under a northern city's grey: the land testers' LOOKS6-4, 26 December 2026). */
		const char* AirWord() const;
		/** How thick the haze lies here against its country's: a mountain province's air is clear, so its ranges read behind the
		 * field (Battle/LandRange.h, on trial "farhills"). 1 anywhere else. */
		double HazeShare() const;
		double SnowLying() const;
		/** The shell holes' earth for this ground (LandCrater::SetEarth), empty for the bocage's own. */
		const char* EarthWord() const;

	private:
		FieldMap MakeMap() const;
		struct Impl;
		std::unique_ptr<Impl> In;
	};
}
