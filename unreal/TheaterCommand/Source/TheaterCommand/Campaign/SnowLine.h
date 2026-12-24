#pragma once

#include <cmath>

/**
 * (The front door's mends, 15 December 2026: the Pacific thread's read of the 3D code, item 4-1.) Where the snow lies on
 * the whole-world map east of the Urals.
 *
 * The table's snow line (ACampaignMapActor::SnowLying) comes down from the north as the winter hardens, and slopes
 * south with x, eastward, for Russia's continental winter. On the whole world x keeps growing east of the Urals, across
 * Asia, the Pacific and the Americas, so the line kept sloping: about 33 N at Tokyo, Midway's own latitude in the
 * middle of the Pacific, 25 N at the date line. East of the Urals, on the whole world alone, the line follows a real
 * deep winter instead: about 44.7 N at the Urals (where Europe's line is), 35 N on the North China plain and in Korea,
 * 37 N in Japan, farther north over the open Pacific, about 39 N over the American interior, and back to Europe's
 * line at the seam in the Atlantic. No snow lies south of 30 N there, so none on the subtropical ocean (Midway, Wake,
 * Hawaii) and none between the tropics. West of the Urals, and on every map but the whole world's, the table's own
 * line is used exactly as before: SnowLying asks BeyondUrals first and leaves its old arithmetic untouched.
 *
 * Plain arithmetic with no engine in it, so that the cloud can check it (Tools/snow_line/run.sh).
 *
 * The map's frame (FCampaignMapData): x is 25.7115 units a degree east of 11 W, y 40 units a degree south of 71.4 N;
 * the whole world is 9,256.14 units round, from x = -500 (the seam, 30.45 W).
 */
namespace TheaterSnowLine
{
	inline constexpr double UnitsEast = 25.7115;   // map units to a degree of longitude
	inline constexpr double UnitsSouth = 40.0;     // map units to a degree of latitude
	inline constexpr double Lon0 = -11.0;          // the longitude of x = 0
	inline constexpr double Lat0 = 71.4;           // the latitude of y = 0
	inline constexpr double WorldWest = -500.0;    // the seam
	inline constexpr double WorldRound = 9256.14;  // the world's width
	inline constexpr double SheetsWest = -3345.0;  // where the whole world's sheets begin and end (world-whole.json's frame, x0): Alaska
	inline constexpr double UralsLon = 60.0;       // east of this, the far side's own line
	/** No snow south of this latitude east of the Urals, and all that the line lays north of FloorFull. */
	inline constexpr double FloorLat = 30.0;
	inline constexpr double FloorFull = 32.5;

	inline double Smooth(double A, double B, double X)
	{
		if (X < A)
		{
			return 0.0;
		}
		if (X >= B)
		{
			return 1.0;
		}
		const double T = (X - A) / (B - A);
		return T * T * (3.0 - 2.0 * T);
	}

	/** An x brought into the world's own round, [WorldWest, WorldWest + WorldRound). */
	inline double WrapX(double X)
	{
		return X - std::floor((X - WorldWest) / WorldRound) * WorldRound;
	}

	/** The map x of the Urals' meridian. */
	inline constexpr double UralsX()
	{
		return (UralsLon - Lon0) * UnitsEast;
	}

	/** Whether a place lies east of the Urals, going east round the world to the seam in the Atlantic. */
	inline bool BeyondUrals(double X)
	{
		return WrapX(X) > UralsX();
	}

	/** Degrees east of Greenwich, counted on from the Urals to the seam: 60 to 329.55 (329.55 is 30.45 W). */
	inline double EastOf(double X)
	{
		return Lon0 + WrapX(X) / UnitsEast;
	}

	/** Europe's line, as the table lays it (ACampaignMapActor::SnowLying): kept here so that the far line can meet it. */
	inline constexpr double EuropeLine(double X, double Hard)
	{
		return 120.0 + Hard * (800.0 - 120.0) + 0.22 * (X - 600.0);
	}

	/** The latitude of the snow's line in the deepest winter, by degrees east (from the Urals round to the seam). */
	inline double DeepWinterLat(double East)
	{
		struct FMark
		{
			double Lon, Lat;
		};
		// (The Urals and the seam take Europe's own line, so that the far line meets it on both sides.)
		static constexpr FMark Marks[] = {
			{ 60.0, Lat0 - EuropeLine(UralsX(), 1.0) / UnitsSouth }, // the Urals: about 44.7 N
			{ 75.0, 42.5 },   // the Kazakh steppe
			{ 90.0, 41.0 },   // Dzungaria and the Tarim
			{ 105.0, 37.5 },  // the loess country of the Yellow River
			{ 115.0, 35.5 },  // the North China plain: snow to about 35 N
			{ 125.0, 35.5 },  // Korea
			{ 130.0, 37.0 },  // Japan: about 37 N, Honshu's snow country, none on Kyushu's lowlands
			{ 145.0, 37.0 },
			{ 155.0, 40.0 },  // the Kurils and the open Pacific
			{ 180.0, 45.0 },  // the date line and the Aleutians' sea
			{ 210.0, 50.0 },  // the Gulf of Alaska
			{ 235.0, 44.0 },  // the Pacific coast of North America
			{ 250.0, 39.0 },  // the Rockies and the plains
			{ 280.0, 39.0 },  // the Ohio valley
			{ 290.0, 41.0 },  // New England
			{ 305.0, 47.0 },  // Newfoundland
			{ Lon0 + (WorldWest + WorldRound) / UnitsEast, Lat0 - EuropeLine(WorldWest, 1.0) / UnitsSouth }, // the seam: 57.45 N
		};
		const int Count = static_cast<int>(sizeof(Marks) / sizeof(Marks[0]));
		if (East <= Marks[0].Lon)
		{
			return Marks[0].Lat;
		}
		for (int K = 1; K < Count; ++K)
		{
			if (East <= Marks[K].Lon)
			{
				const double T = (East - Marks[K - 1].Lon) / (Marks[K].Lon - Marks[K - 1].Lon);
				return Marks[K - 1].Lat + T * (Marks[K].Lat - Marks[K - 1].Lat);
			}
		}
		return Marks[Count - 1].Lat;
	}

	/** The snow's line east of the Urals (map y) when the winter is this hard: as far north of the deep winter's as Europe's is. */
	inline double FarLine(double X, double Hard)
	{
		const double Deep = (Lat0 - DeepWinterLat(EastOf(X))) * UnitsSouth;
		return Deep - (1.0 - Hard) * (800.0 - 120.0);
	}

	/** How much of what the line lays is kept at map y: none south of FloorLat, all north of FloorFull. */
	inline double FarKeep(double Y)
	{
		return Smooth(FloorLat, FloorFull, Lat0 - Y / UnitsSouth);
	}

	/**
	 * (Item 4-2, one season for the whole world.) The southern winter's own snow line (map y), coming up from the south
	 * as that winter hardens: about 47 S in its deepest (southern Patagonia, Tierra del Fuego, the far south of New
	 * Zealand), off the map's southern edge (56 S) in a mild one. SouthHard is how hard the winter is south of the
	 * equator this month: the north's of six months on.
	 */
	inline constexpr double SouthDeepLat = -47.0;
	inline double SouthLine(double SouthHard)
	{
		return (Lat0 - SouthDeepLat) * UnitsSouth + (1.0 - SouthHard) * (800.0 - 120.0);
	}

	/**
	 * How deep the snow lies (0 to 1) east of the Urals on the whole world, at map (X, Y), with the table's ragged
	 * edge (its noise, in map units), the northern winter this hard and the southern this hard. The same soft edge as
	 * Europe's: full 170 units on the pole's side of a line, none 60 on the equator's.
	 */
	inline double FarLying(double X, double Y, double Ragged, double Hard, double SouthHard = 0.0)
	{
		double North = 0.0, South = 0.0;
		if (Hard > 0.0)
		{
			const double Line = FarLine(X, Hard);
			North = FarKeep(Y) * (1.0 - Smooth(Line - 170.0, Line + 60.0, Y + Ragged));
		}
		if (SouthHard > 0.0)
		{
			const double Line = SouthLine(SouthHard);
			South = Smooth(Line - 60.0, Line + 170.0, Y + Ragged);
		}
		return North > South ? North : South;
	}

	// ---- (the looks' mend, 22 December 2026: the snow that lies, painted on the ground beyond Europe's own sheet) ----

	/** The equator (map y): south of it the winter that lies is the southern one. */
	inline constexpr double EquatorY = Lat0 * UnitsSouth;

	/**
	 * How much of the mountains' winter snow is laid beyond Europe's sheet, where Lying is what the snow line lays at the
	 * place. Europe's own sheet brings the snow down every mountain in winter, wherever it stands, and its south edge is
	 * at 28.6 N: so west of the Urals all of it as far as 28 N, that the two sheets meet with no line between them, and
	 * none south of 25 N (Africa and Arabia). East of the Urals, eased over ten degrees, only where the snow line lays
	 * snow: none on Formosa's mountains, or New Guinea's, by the month.
	 */
	inline double FarMountains(double X, double Y, double Lying)
	{
		const double West = Smooth(25.0, 28.0, Lat0 - Y / UnitsSouth);
		if (!BeyondUrals(X))
		{
			return West;
		}
		return West + Smooth(UralsLon, UralsLon + 10.0, EastOf(X)) * (Lying - West);
	}

	/**
	 * The snow (0 to 1) of a point of the ground's masks picture beyond Europe's own sheet, with what lies there the
	 * whole year (Was), its bare rock (Rock) and its height on the table (Height). It is Europe's own paint
	 * (ACampaignMapActor::MakeSnowMasks): a thin dusting on the plain, that the country's colour shows through, and the
	 * mountains' snow come down; the mountains' part held to FarMountains.
	 */
	inline double MaskSnow(double Was, double Rock, double Height, double X, double Y, double Lying, double Hard, double SouthHard)
	{
		const double Here = Y > EquatorY ? SouthHard : Hard;
		if (Here <= 0.0)
		{
			return Was;
		}
		const double Plain = 0.15 * std::sqrt(Here) * Lying * (1.0 - 0.35 * Rock);
		const double High = 0.9 * Smooth(5.0 - 1.5 * Here, 6.6 - 1.7 * Here, Height) * FarMountains(X, Y, Lying);
		const double Laid = Plain > High ? Plain : High;
		return Laid > Was ? Laid : Was;
	}

	/**
	 * (tc.Map.TrueSnow, CampaignSnowLook.h: the winter that looks like one.) How much of the ground's colour the plain's
	 * snow takes (0 to 1) where it lies in drifts and bare patches: Patch is the place's own (about -2 in the middle of a
	 * bare patch, 2 in the middle of a drift), Lying what the snow line lays there, Hard how hard the winter is. Cover is
	 * the middle of it and Spread how far a drift stands above and a bare patch below; Edge how sharply the one ends in
	 * the other; toward the winter's edge the bare patches grow (Thaw), until only the thickest drifts lie there.
	 */
	inline double Drift(double Patch, double Lying, double Hard, double Rock, double Cover, double Spread, double Edge, double Thaw, double LessOnRock)
	{
		if (Lying <= 0.0 || Hard <= 0.0)
		{
			return 0.0;
		}
		const double Winter = Lying * std::sqrt(Hard);
		const double Deep = 1.0 / (1.0 + std::exp(-Edge * (Patch - Thaw * (1.0 - Winter))));
		const double Laid = std::sqrt(Winter) * (Cover + Spread * (2.0 * Deep - 1.0)) * (1.0 - LessOnRock * Rock);
		return Laid < 0.0 ? 0.0 : Laid > 1.0 ? 1.0 : Laid;
	}
}
