// The snow line east of the Urals on the whole-world map, its cloud test (Tools/snow_line/run.sh): the game's own
// Campaign/SnowLine.h, no engine.

#include "Campaign/SnowLine.h"

#include <cmath>
#include <cstdio>
#include <string>

using namespace TheaterSnowLine;

namespace
{
	int Checks = 0, Faults = 0;

	void Check(bool bOk, const std::string& What)
	{
		++Checks;
		if (!bOk)
		{
			++Faults;
			std::printf("FAULT: %s\n", What.c_str());
		}
	}

	std::string Fmt(const char* Format, double A, double B = 0.0, double C = 0.0)
	{
		char Buffer[256];
		std::snprintf(Buffer, sizeof(Buffer), Format, A, B, C);
		return Buffer;
	}

	/** The map x of a longitude (degrees east, any turn), in the world's own round. */
	double XOf(double Lon)
	{
		return WrapX((Lon - Lon0) * UnitsEast);
	}

	double YOf(double Lat)
	{
		return (Lat0 - Lat) * UnitsSouth;
	}

	/** The table's ragged edge, at its farthest either way (95 + 40 map units). */
	const double RaggedMost = 135.0;

	/** The most snow at a place in the deepest winter, whatever the ragged edge does there. */
	double MostAt(double Lon, double Lat, double Hard = 1.0)
	{
		return FarLying(XOf(Lon), YOf(Lat), -RaggedMost, Hard);
	}

	/** The snow at a place with the edge where the line is (no ragging). */
	double PlainAt(double Lon, double Lat, double Hard = 1.0)
	{
		return FarLying(XOf(Lon), YOf(Lat), 0.0, Hard);
	}
}

int main()
{
	// The far side begins at the Urals, and goes on east round the world to the seam.
	Check(!BeyondUrals(XOf(37.6)), "Moscow is west of the Urals");
	Check(!BeyondUrals(XOf(59.9)), "the Urals' near side is Europe's");
	Check(!BeyondUrals(-500.0) && !BeyondUrals(0.0) && !BeyondUrals(UralsX()), "the seam to the Urals is Europe's (Iceland, the Atlantic)");
	Check(BeyondUrals(UralsX() + 0.01), "just east of the Urals is the far side");
	Check(BeyondUrals(XOf(139.7)) && BeyondUrals(XOf(-177.4)) && BeyondUrals(XOf(-74.0)), "Tokyo, Midway and New York are on the far side");
	Check(BeyondUrals(UralsX() + WorldRound + 10.0) && !BeyondUrals(UralsX() - WorldRound - 10.0), "an x a turn round is the same place");

	// The far line meets Europe's at the Urals and at the seam, in every month's winter.
	for (int K = 1; K <= 10; ++K)
	{
		const double Hard = K / 10.0;
		const double AtUrals = FarLine(UralsX() + 1.0e-6, Hard), Europe = EuropeLine(UralsX(), Hard);
		Check(std::fabs(AtUrals - Europe) < 1.0e-3, Fmt("at the Urals the far line (%.3f) meets Europe's (%.3f), hard %.1f", AtUrals, Europe, Hard));
		const double AtSeam = FarLine(WorldWest + WorldRound - 1.0e-6, Hard), SeamEurope = EuropeLine(WorldWest, Hard);
		Check(std::fabs(AtSeam - SeamEurope) < 1.0e-3, Fmt("at the seam the far line (%.3f) meets Europe's (%.3f), hard %.1f", AtSeam, SeamEurope, Hard));
	}

	// The deepest winter's line where the old one ran too far south.
	const double OldTokyo = Lat0 - EuropeLine(XOf(139.7), 1.0) / UnitsSouth, OldMidway = Lat0 - EuropeLine(XOf(-177.4), 1.0) / UnitsSouth;
	std::printf("the old line in the deepest winter: Tokyo %.1f N, Midway %.1f N (Midway is at 28.2 N)\n", OldTokyo, OldMidway);
	std::printf("the far line in the deepest winter: Peking %.1f N, Seoul %.1f N, Tokyo %.1f N, Midway's meridian %.1f N, Chicago %.1f N\n",
		DeepWinterLat(116.4), DeepWinterLat(127.0), DeepWinterLat(139.7), DeepWinterLat(EastOf(XOf(-177.4))), DeepWinterLat(EastOf(XOf(-87.6))));

	// The Asian mainland: snow to about 35 N in the deepest winter.
	Check(PlainAt(116.4, 39.9) > 0.9, "Peking lies under snow in the deepest winter");
	Check(PlainAt(116.0, 36.5) > 0.3, Fmt("the North China plain at 36.5 N has snow in the deepest winter (%.2f)", PlainAt(116.0, 36.5)));
	Check(PlainAt(116.0, 35.0) > 0.0 && PlainAt(116.0, 34.0) == 0.0, Fmt("its edge is about 35 N (%.2f at 35 N, %.2f at 34 N)", PlainAt(116.0, 35.0), PlainAt(116.0, 34.0)));
	Check(PlainAt(121.5, 31.2) == 0.0, "none on the Yangtze's delta (Shanghai)");
	Check(PlainAt(127.0, 37.6) > 0.3, "Seoul has snow in the deepest winter");
	// Japan: about 37 N.
	Check(PlainAt(141.3, 43.1) > 0.9, "Hokkaido (Sapporo) lies under snow");
	Check(PlainAt(139.0, 38.5) > 0.3, Fmt("northern Honshu at 38.5 N has snow (%.2f)", PlainAt(139.0, 38.5)));
	Check(PlainAt(139.7, 35.7) < 0.05, Fmt("Tokyo has next to none (%.3f)", PlainAt(139.7, 35.7)));
	Check(PlainAt(130.4, 33.6) == 0.0, "none on Kyushu's lowlands (Fukuoka)");
	// The open Pacific and the tropics: never, whatever the edge does and however hard the winter.
	Check(MostAt(-177.4, 28.2) == 0.0, "never on Midway");
	Check(MostAt(166.6, 19.3) == 0.0, "never on Wake");
	Check(MostAt(-157.9, 21.3) == 0.0, "never on Oahu");
	Check(MostAt(144.8, 13.4) == 0.0 && MostAt(159.9, -9.4) == 0.0, "never on Guam or Guadalcanal");
	Check(MostAt(120.9, 14.6) == 0.0 && MostAt(103.8, 1.3) == 0.0, "never on Manila or Singapore");
	Check(MostAt(-82.4, 23.1) == 0.0 && MostAt(-80.2, 25.8) == 0.0, "never on Havana or Miami");
	double MostSouth = 90.0;
	bool bTropics = false;
	for (double Lon = UralsLon + 0.25; Lon < 329.5; Lon += 0.5)
	{
		for (double Lat = 50.0; Lat >= -56.0; Lat -= 0.25)
		{
			for (int R = -1; R <= 1; ++R)
			{
				for (int H = 1; H <= 4; ++H)
				{
					const double Lying = FarLying(XOf(Lon), YOf(Lat), R * RaggedMost, H / 4.0);
					if (Lying > 0.0)
					{
						MostSouth = std::fmin(MostSouth, Lat);
						bTropics = bTropics || std::fabs(Lat) < 23.44;
					}
				}
			}
		}
	}
	Check(MostSouth >= FloorLat, Fmt("no snow south of %.1f N east of the Urals (the farthest south: %.2f N)", FloorLat, MostSouth));
	Check(!bTropics, "no snow between the tropics east of the Urals");
	std::printf("the farthest south any snow lies east of the Urals, the edge at its most: %.2f N\n", MostSouth);

	// A harder winter brings the line south, never north; none at all with no winter.
	bool bMonotone = true, bNone = true;
	for (double Lon = UralsLon + 0.5; Lon < 329.5; Lon += 1.0)
	{
		for (int H = 0; H < 10; ++H)
		{
			bMonotone = bMonotone && FarLine(XOf(Lon), (H + 1) / 10.0) > FarLine(XOf(Lon), H / 10.0);
		}
		for (double Lat = 75.0; Lat >= -56.0; Lat -= 1.0)
		{
			bNone = bNone && FarLying(XOf(Lon), YOf(Lat), -RaggedMost, 0.0) == 0.0;
		}
	}
	Check(bMonotone, "a harder winter brings the line farther south everywhere");
	Check(bNone, "no snow at all with no winter");
	// The far north still lies under it.
	Check(PlainAt(129.7, 62.0) > 0.99 && PlainAt(-149.9, 61.2) > 0.99 && PlainAt(-97.1, 49.9) > 0.99, "Yakutsk, Anchorage and Winnipeg lie under snow in the deepest winter");
	Check(PlainAt(-87.6, 41.9) > 0.3, "Chicago has snow in the deepest winter");
	Check(PlainAt(-90.1, 30.0) == 0.0 && PlainAt(-118.2, 34.1) == 0.0, "none in New Orleans or Los Angeles");

	// (Item 4-2, one season for the whole world.) South of the equator the winter is the north's of six months on: the
	// southern winter lays its own snow from the south, and the northern lays none there.
	Check(FarLying(XOf(-69.2), YOf(-51.6), 0.0, 0.0, 1.0) > 0.5, "Rio Gallegos lies under snow in the deepest southern winter");
	Check(FarLying(XOf(-68.3), YOf(-54.8), 0.0, 0.0, 1.0) > 0.99, "Ushuaia lies under snow in the deepest southern winter");
	Check(FarLying(XOf(-69.2), YOf(-51.6), -RaggedMost, 1.0, 0.0) == 0.0, "none in Patagonia in the northern winter (its summer)");
	Check(FarLying(XOf(-58.4), YOf(-34.6), RaggedMost, 0.0, 1.0) == 0.0, "never in Buenos Aires");
	Check(FarLying(XOf(145.0), YOf(-37.8), RaggedMost, 0.0, 1.0) == 0.0 && FarLying(XOf(151.2), YOf(-33.9), RaggedMost, 0.0, 1.0) == 0.0, "never in Melbourne or Sydney");
	Check(FarLying(XOf(147.3), YOf(-42.9), 0.0, 0.0, 1.0) == 0.0, "none on Hobart's lowlands (Tasmania's snow is its mountains')");
	double SouthMostNorth = -90.0;
	bool bBothTropics = false;
	for (double Lon = UralsLon + 0.25; Lon < 329.5; Lon += 0.5)
	{
		for (double Lat = 50.0; Lat >= -56.0; Lat -= 0.25)
		{
			for (int R = -1; R <= 1; ++R)
			{
				for (int H = 0; H <= 4; ++H)
				{
					for (int S = 1; S <= 4; ++S)
					{
						const double Lying = FarLying(XOf(Lon), YOf(Lat), R * RaggedMost, H / 4.0, S / 4.0);
						if (Lying > 0.0)
						{
							if (Lat < 0.0)
							{
								SouthMostNorth = std::fmax(SouthMostNorth, Lat);
							}
							bBothTropics = bBothTropics || std::fabs(Lat) < 23.44;
						}
					}
				}
			}
		}
	}
	Check(SouthMostNorth <= -40.0, Fmt("the southern winter's snow lies no nearer the equator than 40 S (the nearest: %.2f)", SouthMostNorth));
	Check(!bBothTropics, "no snow between the tropics in any pair of winters");
	std::printf("the nearest the equator the southern winter's snow lies, the edge at its most: %.2f\n", SouthMostNorth);
	// The northern snow is the same whether or not the southern winter is given.
	bool bNorthSame = true;
	for (double Lon = UralsLon + 0.5; Lon < 329.5; Lon += 2.0)
	{
		for (double Lat = 75.0; Lat >= 0.0; Lat -= 0.5)
		{
			bNorthSame = bNorthSame && FarLying(XOf(Lon), YOf(Lat), 0.0, 0.8) == FarLying(XOf(Lon), YOf(Lat), 0.0, 0.8, 0.9);
		}
	}
	Check(bNorthSame, "north of the equator the southern winter changes nothing");

	// (The looks' mend, 22 December 2026: the snow painted on the ground beyond Europe's own sheet, MaskSnow.) The
	// places of the Mac's January pictures (-TheaterSeason=5: the winter 1 in the north, 0 in the south), on their plains
	// and on a mountain of some 2,900 m, with no rock and no snow of the whole year.
	const double PlainHeight = 0.3, MountainHeight = 6.3;
	auto Painted = [&](double Lon, double Lat, double Ragged, double Height, double Hard = 1.0, double SouthHard = 0.0)
	{
		const double X = XOf(Lon), Y = YOf(Lat);
		return MaskSnow(0.0, 0.0, Height, X, Y, FarLying(X, Y, Ragged, Hard, SouthHard), Hard, SouthHard);
	};
	struct FPlace
	{
		const char* Name;
		double Lon, Lat;
	};
	for (const FPlace& P : { FPlace{ "Sapporo", 141.35, 43.06 }, FPlace{ "Hsinking", 125.32, 43.88 }, FPlace{ "Vladivostok", 131.9, 43.1 }, FPlace{ "Irkutsk", 104.3, 52.3 } })
	{
		Check(Painted(P.Lon, P.Lat, 0.0, PlainHeight) > 0.1, std::string("snow is painted on the ground in January at ") + P.Name + Fmt(" (%.3f)", Painted(P.Lon, P.Lat, 0.0, PlainHeight)));
		Check(Painted(P.Lon, P.Lat, 0.0, PlainHeight, 0.0, 1.0) == 0.0, std::string("none in July at ") + P.Name);
	}
	for (const FPlace& P : { FPlace{ "Shanghai", 121.5, 31.2 }, FPlace{ "Manila", 120.98, 14.6 }, FPlace{ "Midway", -177.4, 28.2 }, FPlace{ "Oahu", -157.9, 21.3 },
		FPlace{ "Sydney", 151.2, -33.9 }, FPlace{ "Port Moresby", 147.2, -9.4 }, FPlace{ "Formosa", 121.0, 23.5 }, FPlace{ "Singapore", 103.8, 1.3 } })
	{
		bool bBare = true;
		for (double Ragged : { -0.6 * RaggedMost, 0.0, 0.6 * RaggedMost })
		{
			for (int H = 0; H <= 4; ++H)
			{
				for (int S = 0; S <= 4; ++S)
				{
					bBare = bBare && Painted(P.Lon, P.Lat, Ragged, PlainHeight, H / 4.0, S / 4.0) == 0.0 && Painted(P.Lon, P.Lat, Ragged, MountainHeight, H / 4.0, S / 4.0) == 0.0;
				}
			}
		}
		Check(bBare, std::string("no month's snow is painted, on the plain or on a mountain, at ") + P.Name);
	}
	Check(Painted(139.7, 35.7, 0.0, PlainHeight) * 255.0 < 2.0, Fmt("next to none at Tokyo (%.4f)", Painted(139.7, 35.7, 0.0, PlainHeight)));
	std::printf("painted in January: Sapporo %.3f, Hsinking %.3f, Tokyo %.4f; Tokyo's most, the ragged edge at its farthest, %.3f\n",
		Painted(141.35, 43.06, 0.0, PlainHeight), Painted(125.32, 43.88, 0.0, PlainHeight), Painted(139.7, 35.7, 0.0, PlainHeight), Painted(139.7, 35.7, -RaggedMost, PlainHeight));
	// It never takes away the snow that lies the whole year, nor lays more than there can be.
	Check(MaskSnow(0.8, 0.0, 0.0, XOf(139.7), YOf(35.7), 1.0, 1.0, 0.0) == 0.8, "the snow of the whole year is kept");
	Check(MaskSnow(0.0, 0.0, 12.0, XOf(130.0), YOf(65.0), 1.0, 1.0, 0.0) <= 0.9 + 1.0e-9, "a mountain takes no more than Europe's");
	// West of the Urals it is Europe's own paint (ACampaignMapActor::MakeSnowMasks) as far south as Europe's sheet goes,
	// so the two sheets meet with no line; and at the Urals and the seam it does not jump.
	bool bEurope = true, bNoStep = true;
	for (int H = 1; H <= 4; ++H)
	{
		const double Hard = H / 4.0;
		for (double Height = 0.0; Height <= 8.0; Height += 0.5)
		{
			for (double Lying = 0.0; Lying <= 1.0; Lying += 0.25)
			{
				for (double Rock = 0.0; Rock <= 1.0; Rock += 0.5)
				{
					const double Plain = 0.15 * std::sqrt(Hard) * Lying, High = 0.9 * Smooth(5.0 - 1.5 * Hard, 6.6 - 1.7 * Hard, Height);
					const double Europes = std::fmax(0.1, std::fmax(Plain * (1.0 - 0.35 * Rock), High));
					for (double Lat : { 70.0, 45.0, 28.6 })
					{
						bEurope = bEurope && std::fabs(MaskSnow(0.1, Rock, Height, XOf(47.0), YOf(Lat), Lying, Hard, 0.0) - Europes) < 1.0e-9;
						const double West = MaskSnow(0.1, Rock, Height, UralsX(), YOf(Lat), Lying, Hard, 0.0), East = MaskSnow(0.1, Rock, Height, UralsX() + 0.01, YOf(Lat), Lying, Hard, 0.0);
						bNoStep = bNoStep && std::fabs(West - East) < 1.0e-3;
					}
				}
			}
		}
	}
	Check(bEurope, "west of the Urals the snow is painted as Europe's own sheet paints it");
	Check(bNoStep, "at the Urals the painted snow does not jump");
	Check(MaskSnow(0.0, 0.0, 9.0, XOf(37.3), YOf(-3.1), 0.0, 1.0, 1.0) == 0.0 && MaskSnow(0.0, 0.0, 9.0, XOf(38.4), YOf(13.2), 0.0, 1.0, 0.0) == 0.0, "no month's snow on Africa's mountains");

	// (tc.Map.TrueSnow, 24 December 2026: drifts and bare patches in place of the dusting.) With the numbers of
	// Campaign/CampaignSnowLook.h: nothing where the line lays nothing; a drift is thick and a bare patch bare; more lies
	// where more is laid, in a harder winter and off the rock; and at the winter's edge only the thickest drifts are left.
	{
		auto Laid = [](double Patch, double Lying, double Hard = 1.0, double Rock = 0.0) { return Drift(Patch, Lying, Hard, Rock, 0.38, 0.3, 2.6, 2.2, 0.45); };
		bool bBareThere = true, bGrows = true, bWithin = true;
		for (double Patch = -4.0; Patch <= 4.0; Patch += 0.25)
		{
			bBareThere = bBareThere && Laid(Patch, 0.0) == 0.0 && Laid(Patch, 1.0, 0.0) == 0.0;
			for (double Lying = 0.05; Lying <= 1.0; Lying += 0.05)
			{
				bGrows = bGrows && Laid(Patch + 0.25, Lying) >= Laid(Patch, Lying) && Laid(Patch, Lying) >= Laid(Patch, Lying - 0.05) && Laid(Patch, Lying) >= Laid(Patch, Lying, 0.5) && Laid(Patch, Lying) >= Laid(Patch, Lying, 1.0, 0.5);
				bWithin = bWithin && Laid(Patch, Lying) >= 0.0 && Laid(Patch, Lying) <= 0.68 + 1.0e-9;
			}
		}
		Check(bBareThere, "no drifts where no snow lies");
		Check(bGrows, "the drifts grow with the snow, the winter and the lie of the ground");
		Check(bWithin, "a third of the country's colour shows through the deepest drift");
		Check(Laid(2.0, 1.0) > 0.6 && Laid(-2.0, 1.0) < 0.15, Fmt("a drift is thick (%.2f)", Laid(2.0, 1.0)) + Fmt(" and a bare patch bare (%.2f)", Laid(-2.0, 1.0)));
		Check(Laid(0.0, 0.3) < 0.1 && Laid(2.5, 0.3) > 0.2, Fmt("at the winter's edge the middling ground is bare (%.2f)", Laid(0.0, 0.3)) + Fmt(" and the thickest drifts are left (%.2f)", Laid(2.5, 0.3)));
	}

	std::printf("%d checks, %d faults\n", Checks, Faults);
	return Faults == 0 ? 0 : 1;
}
