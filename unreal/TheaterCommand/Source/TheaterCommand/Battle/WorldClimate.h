#pragma once

/**
 * The art director's climate table, the one map of the world's climates every battle reads (moved here unchanged from
 * Battle/LandScape.cpp, where LandScape::ClimateAt still answers from it, so that the air battle's ground,
 * Battle/AirLandClimate, chooses its country from the same boxes without a second map; plain C++, no engine).
 */
namespace WorldClimate
{
	struct Box
	{
		const char* Look;
		double West, East, South, North;
	};
	/** The art director's climate table (art-director/world/world-climate-boxes.json, 14 November 2026): read in order, a
	 * later box painting over an earlier one. The campaign map paints its ground from the same table. */
	inline constexpr Box Boxes[] = {
		{ "tundra", -180, 180, 66, 90 }, // the far north
		{ "taiga", -180, 180, 50, 66 }, // the northern forest belt
		{ "temperate", -180, 180, 30, 50 }, // the middle latitudes
		{ "savanna", -180, 180, 8, 30 }, // the northern tropics, where no other box says otherwise
		{ "jungle", -180, 180, -8, 8 }, // the equator
		{ "savanna", -180, 180, -25, -8 }, // the southern tropics
		{ "drysouth", -180, 180, -35, -25 }, // the southern dry belt
		{ "temperate", -180, 180, -47, -35 }, // the southern middle latitudes
		{ "steppe", -180, 180, -60, -47 }, // the far south
		{ "temperate", -11, 60, 50, 57.5 }, // Britain to central Russia
		{ "temperate", 4, 20, 55, 60 }, // southern Scandinavia
		{ "tundra", 14, 42, 67.5, 72 }, // Lapland and Kola
		{ "drysouth", -10, 45, 34, 44 }, // the Mediterranean
		{ "prairie", 28, 42, 45, 51 }, // the Ukraine
		{ "steppe", 42, 60, 44, 51 }, // the lower Volga
		{ "desert", -18, 40, 16, 33 }, // the Sahara
		{ "drysouth", -10, 12, 33.5, 37.5 }, // the Maghreb coast
		{ "desert", 34, 60, 12, 33 }, // Arabia and the Syrian desert
		{ "steppe", 44, 62, 26, 38 }, // the Iranian plateau
		{ "desert", 52, 61, 28, 35 }, // the Iranian salt deserts
		{ "jungle", -14, 10, 4, 8.5 }, // the Guinea coast
		{ "jungle", 8, 30, -6, 5.5 }, // the Congo basin
		{ "savanna", 30, 42, -12, 6 }, // East Africa
		{ "steppe", 40, 52, -1, 12 }, // the Horn of Africa
		{ "desert", 11, 20, -30, -16 }, // the Namib
		{ "steppe", 19, 27, -28, -19 }, // the Kalahari
		{ "prairie", 24, 31, -31, -25 }, // the veld
		{ "drysouth", 17, 26, -35, -31 }, // the Cape
		{ "monsoon", 29, 33, -31, -26 }, // the Natal coast
		{ "jungle", 47.5, 51, -25, -12 }, // eastern Madagascar
		{ "steppe", 47, 85, 46, 53 }, // the Kazakh steppe
		{ "desert", 52, 68, 37, 45 }, // the Turan deserts
		{ "steppe", 60, 70, 29, 37 }, // Afghanistan
		{ "desert", 58, 67, 24, 30 }, // Baluchistan
		{ "dryplain", 72, 88, 8, 30 }, // the plains of India
		{ "dryplain", 67, 76, 24, 33 }, // the Indus
		{ "desert", 68, 74, 24, 29.5 }, // the Thar
		{ "jungle", 73, 77.5, 8, 20 }, // the Malabar coast
		{ "jungle", 79, 82, 5.5, 10 }, // Ceylon
		{ "monsoon", 85, 95, 20, 28 }, // Bengal and Assam
		{ "alpine", 76, 102, 28.5, 37 }, // Tibet
		{ "desert", 76, 92, 36.5, 42 }, // the Taklamakan
		{ "steppe", 80, 92, 43, 48 }, // Dzungaria
		{ "steppe", 88, 120, 44, 50.5 }, // Mongolia
		{ "desert", 92, 112, 39, 45 }, // the Gobi
		{ "dryplain", 108, 122, 32, 41 }, // the North China plain
		{ "prairie", 120, 131, 41, 49 }, // Manchuria
		{ "temperate", 124.5, 131, 38, 42 }, // northern Korea and the hills east of Mukden (added 14 Nov...
		{ "temperate", 126.5, 131, 42, 44.5 }, // the Changbai hills (added 14 November; after Manchuria an...
		{ "taiga", 128, 142, 44, 56 }, // the Amur and the coast range
		{ "monsoon", 100, 123, 21, 32 }, // central and southern China
		{ "jungle", 92, 110, 8, 24 }, // Burma, Siam and Indochina
		{ "monsoon", 98, 106, 12, 18 }, // the plain of Siam
		{ "monsoon", 94.5, 97, 16, 23 }, // the Irrawaddy
		{ "monsoon", 104.5, 108, 19.5, 22 }, // Tonkin
		{ "monsoon", 104, 107, 9, 12 }, // the Mekong delta
		{ "jungle", 95, 160, -11, 20 }, // Malaya, the Indies, the Philippines and New Guinea
		{ "monsoon", 105, 115, -9, -6 }, // Java
		{ "taiga", 140, 146, 42, 46 }, // Hokkaido
		{ "monsoon", 129.5, 142.5, 30.5, 41.5 }, // Japan south of Hokkaido (added 14 November; keep the wood...
		{ "monsoon", 123, 131.5, 24, 30.5 }, // the Ryukyu islands
		{ "monsoon", 124.5, 129.5, 34, 39 }, // southern Korea
		{ "tundra", 158, 192, 58, 72 }, // Chukotka and northern Kamchatka
		{ "steppe", 114, 150, -36, -17 }, // the dry margin of Australia
		{ "desert", 117, 141, -31, -19.5 }, // the Australian desert
		{ "savanna", 120, 146, -18.5, -11 }, // the tropical north of Australia
		{ "jungle", 144.5, 147, -19, -10.5 }, // the Queensland coast
		{ "temperate", 148.5, 154, -38, -24 }, // the east coast of Australia
		{ "prairie", 140, 148.5, -37, -32 }, // the Murray
		{ "temperate", 143, 149, -44, -37 }, // Victoria and Tasmania
		{ "drysouth", 114.5, 119, -35.5, -30.5 }, // the south-west corner
		{ "temperate", 166, 179, -47.5, -34 }, // New Zealand
		{ "jungle", 150, 230, -25, 25 }, // the islands of the Pacific
		{ "tundra", -168, -141, 67.5, 72 }, // the north slope of Alaska
		{ "tundra", -168, -158, 58, 67 }, // the Bering coast
		{ "tundra", -112, -60, 62, 72 }, // the barren grounds
		{ "tundra", -96, -60, 57, 62 }, // Hudson Bay and Ungava
		{ "ice", -56, -18, 60, 72 }, // the Greenland ice cap
		{ "tundra", -25, -13, 63, 67 }, // Iceland
		{ "taiga", -136, -122, 48, 60 }, // the rain coast
		{ "prairie", -114, -96, 49, 54 }, // the prairie provinces
		{ "prairie", -104, -95, 30, 49 }, // the Great Plains
		{ "steppe", -120, -104, 38, 49 }, // the sagebrush country
		{ "desert", -118, -106, 28, 38 }, // the south-western deserts
		{ "desert", -116, -108, 23, 32 }, // Sonora and Lower California
		{ "steppe", -106, -99, 20, 29 }, // the Mexican plateau
		{ "drysouth", -124, -118, 32, 40 }, // California
		{ "temperate", -97, -75, 25, 31 }, // the Gulf coast and Florida
		{ "drysouth", -106, -97, 16, 22 }, // the Pacific slope of Mexico
		{ "jungle", -98, -77, 7, 19 }, // Yucatan and Central America
		{ "monsoon", -85, -59, 10, 24 }, // the Caribbean islands
		{ "jungle", -79, -47, -13, 7 }, // the Amazon
		{ "jungle", -62, -50, 2, 9 }, // the Guianas
		{ "savanna", -73, -61, 4, 10 }, // the Llanos
		{ "savanna", -45, -35, -16, -3 }, // the dry north-east of Brazil
		{ "monsoon", -48, -39, -26, -14 }, // the Atlantic coast of Brazil
		{ "alpine", -72, -65, -24, -14 }, // the Altiplano
		{ "desert", -81.5, -79.5, -7, -4 }, // the Sechura coast of Peru
		{ "desert", -80.5, -78, -10, -7 }, // the coast of Peru at Trujillo
		{ "desert", -79, -76.3, -13, -10 }, // the coast of Peru at Lima
		{ "desert", -77, -74.5, -15.5, -13 }, // the coast of Peru at Ica
		{ "desert", -75.5, -71.5, -17, -15.5 }, // the coast of Peru at Arequipa
		{ "desert", -72.5, -69.9, -18.5, -17 }, // the coast at Tacna and Arica
		{ "desert", -71, -68, -27, -18.5 }, // the Atacama
		{ "prairie", -66, -56, -40, -29 }, // the Pampas
		{ "prairie", -58, -49, -35, -27 }, // Uruguay and the far south of Brazil
		{ "steppe", -73, -62, -53, -39 }, // Patagonia
		{ "taiga", -76, -71.5, -55, -37 }, // the wet coast of southern Chile
		{ "drysouth", -73, -70, -37, -30 }, // central Chile
	};

	/** The climate's word at a place (later boxes over earlier): "temperate", "desert", "drysouth", "jungle", "monsoon",
	 * "steppe", "prairie", "savanna", "dryplain", "taiga", "tundra", "alpine", "ice". */
	inline const char* At(double Lat, double Lon)
	{
		while (Lon > 180.0) Lon -= 360.0;
		while (Lon < -180.0) Lon += 360.0;
		const char* Out = "temperate";
		for (const Box& B : Boxes)
		{
			// (the Pacific's box runs on past the date line: its east is 230)
			const bool bLon = (Lon >= B.West && Lon <= B.East) || (B.East > 180.0 && Lon + 360.0 >= B.West && Lon + 360.0 <= B.East);
			if (bLon && Lat >= B.South && Lat <= B.North) Out = B.Look;
		}
		return Out;
	}

	/**
	 * Whether a land battle's ground at a place is the sand of the desert: the campaign's own word for the province, the
	 * climate's, or Mesopotamia's plain (the climate's steppe). LandScape::CountryOf paints the ground by it and LandKit
	 * dresses the vehicles by it, so that a tank in Cairo ("urban") or Benghazi ("plains") wears the coat of the sand she
	 * stands on (the land testers' LOOKS6-2, 26 December 2026).
	 */
	inline bool Sand(double Lat, double Lon, bool bDesertWord, bool bHigh)
	{
		const auto Is = [](const char* P, const char* Q)
		{
			while (*P && *P == *Q) ++P, ++Q;
			return *P == *Q;
		};
		const char* C = At(Lat, Lon);
		if (bDesertWord || Is(C, "desert")) return true;
		return Is(C, "steppe") && !bHigh && Lat > 0.0 && Lat < 34.5 && Lon >= 25.0 && Lon < 48.5;
	}

	/** Whether any box of this look holds the place, whether or not a later box paints over it there. */
	inline bool Within(double Lat, double Lon, const char* Look)
	{
		while (Lon > 180.0) Lon -= 360.0;
		while (Lon < -180.0) Lon += 360.0;
		for (const Box& B : Boxes)
		{
			const bool bLon = (Lon >= B.West && Lon <= B.East) || (B.East > 180.0 && Lon + 360.0 >= B.West && Lon + 360.0 <= B.East);
			bool bSame = true;
			for (const char *P = B.Look, *Q = Look; bSame && (*P || *Q); ++P, ++Q) bSame = *P == *Q;
			if (bSame && bLon && Lat >= B.South && Lat <= B.North) return true;
		}
		return false;
	}
}
