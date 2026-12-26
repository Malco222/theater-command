#include "Battle/LandScape.h"

#include "Battle/WorldClimate.h"

#include <algorithm>
#include <cstring>

namespace LandScape
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;

		double Lattice(int64_t I, int64_t J, uint64_t S)
		{
			return Unit(Mix(static_cast<uint64_t>(I) * 0x9E3779B97F4A7C15ull + static_cast<uint64_t>(J) * 0xC2B2AE3D27D4EB4Full + S * 0x165667B19E3779F9ull)) * 2.0 - 1.0;
		}
		double Fade(double T) { return T * T * T * (T * (T * 6.0 - 15.0) + 10.0); }

		bool Is(const char* A, const char* B) { return std::strcmp(A, B) == 0; }
	}

	double Noise(double X, double Y, uint64_t S)
	{
		const double FX = std::floor(X), FY = std::floor(Y);
		const int64_t I = static_cast<int64_t>(FX), J = static_cast<int64_t>(FY);
		const double U = Fade(X - FX), V = Fade(Y - FY);
		const double A = Lattice(I, J, S), B = Lattice(I + 1, J, S), C = Lattice(I, J + 1, S), D = Lattice(I + 1, J + 1, S);
		return Lerp(Lerp(A, B, U), Lerp(C, D, U), V);
	}

	double Fbm(double X, double Y, double Scale, int Octaves, uint64_t S)
	{
		double Sum = 0.0, Weight = 1.0, Total = 0.0, F = 1.0 / Scale;
		for (int O = 0; O < Octaves; ++O)
		{
			Sum += Weight * Noise(X * F + O * 17.31, Y * F - O * 9.13, S + static_cast<uint64_t>(O) * 101u);
			Total += Weight;
			Weight *= 0.5;
			F *= 2.03;
		}
		return Sum / Total;
	}

	const char* NameOf(Look L)
	{
		switch (L)
		{
		case Look::Bocage: return "bocage";
		case Look::Steppe: return "steppe";
		case Look::Desert: return "desert";
		case Look::Med: return "med";
		case Look::Jungle: return "jungle";
		case Look::Island: return "island";
		case Look::Farmland: return "farmland";
		case Look::Dry: return "drysteppe";
		case Look::Rice: return "rice";
		case Look::America: return "america";
		case Look::Plain: return "plain";
		case Look::City: return "city";
		default: return "";
		}
	}

	Look LookOf(const std::string& Word)
	{
		for (int K = 0; K < static_cast<int>(Look::Count); ++K)
			if (Word == NameOf(static_cast<Look>(K))) return static_cast<Look>(K);
		if (Word == "mediterranean" || Word == "drysouth" || Word == "italy") return Look::Med;
		if (Word == "pacific" || Word == "beach" || Word == "atoll") return Look::Island;
		if (Word == "dry" || Word == "mongolia" || Word == "khalkhin") return Look::Dry;
		if (Word == "paddy" || Word == "paddies" || Word == "china" || Word == "monsoon") return Look::Rice;
		if (Word == "usa" || Word == "midwest" || Word == "cornbelt" || Word == "northamerica") return Look::America;
		if (Word == "dryplain" || Word == "manchuria" || Word == "northchina" || Word == "india") return Look::Plain;
		if (Word == "ruins" || Word == "urban" || Word == "town") return Look::City;
		return Look::Count;
	}

	const char* ClimateAt(double Lat, double Lon)
	{
		// (the table is Battle/WorldClimate.h's, shared with the air battle's ground)
		return WorldClimate::At(Lat, Lon);
	}

	/**
	 * The look of each place from its own climate (release 2, on trial "climate": the land playtest's GROUND-8, -9, -10
	 * and -12, 15 December 2026). Off, every place as before. On: the climate table's gaps mended where it named the wrong
	 * country (ClimateOf: Delhi's plain out of the Tibet box); the Levant and the Transcaucasian lowland the dry south's,
	 * not Russia's farmland (CountryOf); the winter by latitude, height and hemisphere, not by a longitude floor, the
	 * Anatolian, Armenian and Iranian plateaus given theirs (WinterOf); and the campaign's own weather word for the month
	 * over it (SnowOf): thaw mud lays no snow, a snowing month at least a fresh fall where the country holds snow at all,
	 * rain thins it.
	 */
	static bool ClimateMended(const LandField::Field& F) { return !F.Trial.empty() && F.Tried("climate"); }

	bool InlandBalkans(double Lat, double Lon)
	{
		return Lat >= 41.6 && Lat <= 45.2 && Lon <= 29.0 && Lon >= 17.3 + 1.7 * std::max(0.0, 44.0 - Lat);
	}

	/** ClimateAt, mended on trial "climate": the Indo-Gangetic plain under the Himalaya's foot (Delhi, the Punjab's east)
	 * out of the Tibet box, which reached south to 28.5 N. */
	const char* ClimateOf(const LandField::Field& F)
	{
		const char* C = ClimateAt(F.Lat, F.Lon);
		if (!ClimateMended(F)) return C;
		if (Is(C, "alpine") && F.Lat < 30.2 && F.Lon >= 72.0 && F.Lon < 81.0) return "dryplain";
		// (the Mediterranean's box reaches to 44 N from the Atlantic to the Caspian. Behind the Dinaric Alps it is another
		// country: Bosnia, Serbia, the Kosovo field, Skopje and Bulgaria are oak and beech, meadows and snow in winter; and
		// so is the north foot of the Caucasus. The Adriatic's shore and Mostar, Macedonia's and Thrace's south keep theirs)
		if (Is(C, "drysouth") && InlandBalkans(F.Lat, F.Lon)) return "temperate";
		if (Is(C, "drysouth") && F.Lat >= 42.6 && F.Lon >= 41.5 && F.Lon < 45.5) return "temperate";
		// (Casablanca and the strip of the Maghreb between the coast's box and the Sahara's: it fell through to the middle
		// latitudes, a green northern farm south of Fez's olives: the land testers' LOOKS6-5)
		if (Is(C, "temperate") && F.Lat >= 32.5 && F.Lat < 34.5 && F.Lon >= -10.0 && F.Lon < 12.0) return "drysouth";
		return C;
	}

	/** The country's look at a place from the climate (Pick's, without a recording's word or the city's). */
	Look CountryOf(const LandField::Field& F)
	{
		const char* C = ClimateOf(F);
		if (F.Terrain == "desert" || Is(C, "desert")) return Look::Desert;
		// (on trial "climate": the Levant (Lebanon, Damascus) and the Transcaucasian lowland (Kirovabad), which fell between
		// the Mediterranean's box and the desert's into the middle latitudes' "temperate", the dry south's look, as Syria,
		// Yerevan and Tbilisi already are; Mesopotamia's plain (Baghdad) the desert's, not the Mongolian steppe's)
		if (ClimateMended(F) && F.Lat > 0.0 && F.Lon >= 25.0 && F.Lon <= 50.0)
		{
			if (Is(C, "temperate") && F.Lat < 41.5) return Look::Med;
			if (Is(C, "steppe") && F.Lat < 34.5 && F.Lon < 48.5 && F.Terrain != "mountain" && F.Terrain != "hills") return Look::Desert;
		}
		// Rice country (release 2, on trial "rice" until the art director passes it and the Mac holds its frame rate):
		// central and southern China north of the Burma and Indochina boxes, Korea, Japan south of Hokkaido and the
		// Ryukyus; a beach or an islet there keeps the island's. Burma's, Siam's, Tonkin's and the Mekong's paddies stay
		// the jungle's mainland look.
		if (F.Tried("rice") && F.Terrain != "island" && F.Terrain != "beach" &&
			((Is(C, "monsoon") && F.Lat >= 22.0 && F.Lon >= 98.0) || (Is(C, "temperate") && F.Lon > 124.0 && F.Lon < 131.5 && F.Lat > 33.0 && F.Lat < 42.0)))
			return Look::Rice;
		// The dry plains (release 2, on trial "plain"): the North China plain, the Indus and the plains of India (the
		// climate's dry plain) and Manchuria's prairie; a beach or an islet keeps the island's.
		if (F.Tried("plain") && F.Terrain != "island" && F.Terrain != "beach" &&
			(Is(C, "dryplain") || (Is(C, "prairie") && F.Lon > 118.0 && F.Lon < 132.0 && F.Lat > 40.0 && F.Lat < 50.0)))
			return Look::Plain;
		// North America's farm country (release 2, on trial "america"): the temperate belt from the Pacific coast to
		// Newfoundland; a beach or an islet keeps the island's.
		if (F.Tried("america") && F.Lon > -125.0 && F.Lon < -52.0 && F.Lat > 28.0 && F.Lat < 56.0 &&
			(Is(C, "temperate") || Is(C, "prairie")) && F.Terrain != "island" && F.Terrain != "beach")
			return Look::America;
		if (Is(C, "drysouth")) return Look::Med;
		if (Is(C, "jungle") || Is(C, "monsoon") || Is(C, "savanna"))
		{
			// (a shore in the battle, or a coral islet: the island's beach and palms; inland, the jungle)
			if (F.Terrain == "coast" || F.Terrain == "island" || F.Terrain == "beach") return Look::Island;
			size_t Water = 0, All = 0;
			for (const int G : F.Ground)
			{
				++All;
				if (G >= 0 && static_cast<size_t>(G) < F.Grounds.size() && F.Grounds[static_cast<size_t>(G)] == "water") ++Water;
			}
			return All && Water * 12 > All ? Look::Island : Look::Jungle;
		}
		// The dry steppe east of the Volga (Mongolia, Khalkhin Gol, Kazakhstan, Iran, the Horn): short grass and sand, no
		// farms. The lower Don and the Volga by Stalingrad stay the east's farmland and its winter; the Kalmyk steppe south
		// of them (Elista, the Black Lands) is grazing land without a wood or a plough, and so the dry steppe's too.
		if (Is(C, "steppe") && (!(F.Lon > 38.0 && F.Lon < 47.0 && F.Lat > 43.0) || (F.Lon > 43.2 && F.Lat > 44.4 && F.Lat < 47.4))) return Look::Dry;
		// Normandy, Brittany and Maine (the bocage proper) and the hedged fields of England keep the bocage.
		// (the bocage proper: Normandy, Maine, Brittany and the Vendée; Flanders, Picardy and Champagne east of it are open
		// farmland, and so is France in 1940 from Sedan to the Somme: the production lead, 22 November)
		if (Is(C, "temperate") && F.Lon < 0.6 && F.Lon > -5.5 && F.Lat > 46.5 && F.Lat < 49.9) return Look::Bocage;
		if (Is(C, "temperate") && F.Lon < 1.8 && F.Lon > -6.0 && F.Lat >= 49.9 && F.Lat < 55.5) return Look::Bocage; // (England's hedged fields)
		// The open country of central and eastern Europe, the steppe without a recording's lay, the northern forest.
		return Look::Farmland;
	}

	Look Pick(const LandField::Field& F)
	{
		if (!F.Look.empty())
		{
			const Look L = LookOf(F.Look);
			// (a recording's "city", "ruins", "urban" or "town" takes the city only while it is on trial; off, the
			// country's look as ever)
			if (L != Look::Count && (L != Look::City || F.Tried("city"))) return L;
		}
		if (F.Steppe.bOn) return Look::Steppe;
		// A town or a city the rules laid with streets (release 2, on trial "city" until the art director passes it and
		// the Mac holds its frame rate): its ruined blocks over whatever country lies round it.
		if (F.Tried("city") && IsCityField(F)) return Look::City;
		return CountryOf(F);
	}

	/**
	 * How hard the winter is at a place on trial "climate" (0 none, 1 Russia's), by latitude and the continent, the high
	 * plateaus and the terrain's height, either side of the equator: the east's continental winter fading south of 45 N to
	 * none by 38 N (the Levant and Iraq had none of it); central Europe's and the Balkans' fading the same way; the
	 * Atlantic's mild lowlands as before; the Anatolian plateau (Ankara, Konya, Kayseri, Sivas, Erzurum, Van, some 900 to
	 * 2,000 m) and the Iranian one theirs, though the rules call their ground plains or hills; a mountain's and a hill's
	 * winter harder, less so toward the tropics. The dry south (L Med) has snow only on its heights and plateaus, by
	 * latitude: Granada's sierra and Cassino's mountains, not Gibraltar or the Levant's coast.
	 */
	static double WinterOf(const LandField::Field& F, Look L)
	{
		const double Lat = std::fabs(F.Lat), Lon = F.Lon;
		const bool bNorth = F.Lat > 0.0;
		const bool bPlateau = bNorth && ((Lat >= 37.3 && Lat <= 40.5 && Lon >= 30.5 && Lon <= 45.0) || (Lat >= 30.0 && Lat <= 39.0 && Lon >= 45.5 && Lon <= 61.0));
		const double Up = F.Terrain == "mountain" ? 0.3 : F.Terrain == "hills" ? 0.1 : 0.0;
		double W;
		if (Lat >= 58.0) W = 1.0;
		else if (bNorth && Lon >= 22.0 && Lon < 60.0) W = (0.55 + 0.45 * Smooth(44.0, 55.0, Lat)) * Smooth(38.0, 45.0, Lat);
		else if (bNorth && Lon >= 6.0 && Lon < 22.0) W = (0.3 + 0.4 * Smooth(45.0, 54.0, Lat)) * Smooth(36.0, 44.0, Lat);
		else if (bNorth && Lon >= 60.0 && Lon < 140.0) W = Smooth(38.0, 52.0, Lat); // (Siberia's and the Kazakh steppe's)
		else W = 0.12 * Smooth(48.0, 53.0, Lat);
		if (bNorth && Lat >= 49.4 && Lat <= 51.0 && Lon >= 4.6 && Lon <= 7.6) W = std::max(W, 0.78);
		if (bPlateau) W = std::max(W, 0.45);
		W += Up * Smooth(30.0, 40.0, Lat);
		if (L == Look::Med) W = 2.0 * Up * Smooth(30.0, 42.0, Lat) + (bPlateau ? 0.45 : 0.0);
		if (L == Look::Dry) W *= 0.75;
		return W;
	}

	namespace
	{
		/** Whether a field's broadleaf trees drop their leaves (a city's as the country's woods round it). */
		bool Sheds(const LandField::Field& F, Look L)
		{
			if (L == Look::City) L = CountryOf(F);
			return L == Look::Bocage || L == Look::Steppe || L == Look::Farmland || L == Look::Rice || L == Look::America || L == Look::Plain;
		}
	}

	bool LeaflessOf(const LandField::Field& F, Look L)
	{
		if (!Sheds(F, L)) return false;
		if (F.Month < 1 || F.Month > 12) return false;
		const double Lat = std::fabs(F.Lat);
		if (Lat < 28.0) return false;
		const int M = F.SeasonMonth();
		if (M == 12 || M == 1 || M == 2) return true;
		if (M == 11 || M == 3) return Lat >= 44.0;
		return M == 4 && Lat >= 52.0;
	}

	double TurnedOf(const LandField::Field& F, Look L)
	{
		if (F.Month < 1 || F.Month > 12 || !Sheds(F, L) || LeaflessOf(F, L)) return 0.0;
		// How early the frost comes, as a latitude of western Europe's: Boston and the Ardennes turn in the same weeks,
		// eight degrees apart; Seoul, Hokkaido and Manchuria earlier still for where they lie, Russia by its hard autumn.
		const double Lat = std::fabs(F.Lat);
		const double As = Lat + (F.Lat < 0.0 ? 0.0 : F.Lon < -52.0 ? 8.0 : F.Lon > 100.0 ? 10.0 : F.Lon > 20.0 && Lat > 47.0 ? 5.0 : 0.0);
		if (Lat < 28.0) return 0.0;
		switch (F.SeasonMonth())
		{
		case 9: return 0.7 * Smooth(56.0, 65.0, As);
		case 10: return 0.92 * Smooth(39.0, 50.0, As);
		case 11: return 0.92 * Smooth(33.0, 42.0, As); // (where they still hang: south of 44 degrees)
		default: return 0.0;
		}
	}

	double SnowOf(const LandField::Field& F, Look L)
	{
		if (F.Snow >= 0.0) return Clamp01(F.Snow);
		if (L == Look::City) L = CountryOf(F); // (a city's winter the country's round it)
		if (L == Look::Desert || L == Look::Jungle || L == Look::Island) return 0.0;
		const double Lat = F.Lat, Lon = F.Lon;
		// How hard the winter is here (0 the Atlantic's mild lowlands, 1 Russia's): north and east harder; the Ardennes'
		// and the Eifel's uplands as hard as Poland's; mountains harder.
		double W;
		if (Lat >= 58.0) W = 1.0;
		else if (Lon >= 22.0) W = 0.55 + 0.45 * Smooth(44.0, 55.0, Lat);
		else if (Lon >= 6.0) W = 0.3 + 0.4 * Smooth(45.0, 54.0, Lat);
		else W = 0.12 * Smooth(48.0, 53.0, Lat);
		if (Lat >= 49.4 && Lat <= 51.0 && Lon >= 4.6 && Lon <= 7.6) W = std::max(W, 0.78);
		if (F.Terrain == "mountain") W += 0.3;
		else if (F.Terrain == "hills") W += 0.1;
		if (L == Look::Med) W = F.Terrain == "mountain" ? 0.6 : F.Terrain == "hills" ? 0.3 : 0.0;
		if (L == Look::Dry) W *= 0.75; // (the dry steppe's winter is hard, but its snow thin and blown)
		// (rice country's winter by its latitude alone: none on the Yangtze's delta, a cold January in Korea and north Honshu)
		if (L == Look::Rice) W = Smooth(30.0, 44.0, Lat) + (F.Terrain == "mountain" ? 0.3 : F.Terrain == "hills" ? 0.1 : 0.0);
		// (the American farm belt's winter: continental, snow from Iowa and Ohio north, thinner and blown on the plains)
		if (L == Look::America)
			W = Smooth(35.0, 45.0, Lat) * (Lon < -96.5 ? 0.85 : 1.0) + (F.Terrain == "mountain" ? 0.3 : F.Terrain == "hills" ? 0.1 : 0.0);
		// (the dry plains: Manchuria's long hard winter; the North China plain's dry and mostly bare; none in India)
		if (L == Look::Plain) W = (Lon < 95.0 ? 0.0 : Smooth(37.0, 47.0, Lat)) + (F.Terrain == "mountain" ? 0.3 : F.Terrain == "hills" ? 0.1 : 0.0);
		const bool bMended = ClimateMended(F);
		// (The front door's mends, one season for the whole world: south of the equator the winter is its own, June to
		// August, and as hard as its latitude makes it: none on the lowlands of Australia, South Africa, the Plate or New
		// Zealand, southern Patagonia's and Tierra del Fuego's real; mountains harder, as in the north. North of it, as before.)
		if (Lat < 0.0) W = Smooth(42.0, 54.0, -Lat) + (F.Terrain == "mountain" ? 0.3 : F.Terrain == "hills" ? 0.1 : 0.0);
		// (on trial "climate": north of the equator the winter by latitude and height, WinterOf, for the looks whose winter
		// this reads; rice country's, America's and the dry plains' keep their own above; the south's is the front door's)
		else if (bMended && L != Look::Rice && L != Look::America && L != Look::Plain) W = WinterOf(F, L);
		const int M = F.SeasonMonth();
		const double ByMonth = (M == 12 || M == 1 || M == 2) ? 1.0 : (M == 11 || M == 3) ? (W > 0.85 ? 0.9 : 0.5) : (M == 10 || M == 4) ? (W > 0.95 ? 0.4 : 0.0) : 0.0;
		double Cold = W * ByMonth;
		if (bMended)
		{
			// The campaign's own word for the month over the place (the campaign map's weather, LandFeed's "weather"):
			// the thaw's mud lays no snow; a snowing month lays at least a fresh fall wherever the country holds snow at
			// all (the dry south only on its heights); rain thins what lies to an old crust in a hard winter, else none.
			if (F.Weather == "mud") return 0.0;
			if (F.Weather == "snow" && (L != Look::Med || W >= 0.12)) Cold = std::max(Cold, 0.4);
			if (F.Weather == "rain" && Cold >= 0.35 && W <= 0.85) return 0.0;
		}
		if (Cold < 0.35) return 0.0;
		// (each battle's own: a fresh fall, an old crust thinned by thaw)
		const double Vary = 0.85 + 0.3 * Unit(Hash(F.Seed ^ 0x5A0Full, static_cast<uint64_t>(M)));
		const double Lying = Clamp01((0.3 + 0.7 * Smooth(0.35, 0.9, Cold)) * Vary);
		if (bMended && F.Weather == "rain") return std::min(Lying, 0.3);
		return Lying;
	}

	bool EastGold(Look L, double SnowLying, double Lat, double Lon, int Month, const std::string& Trial)
	{
		if (L != Look::Farmland || SnowLying > 0.3 || Month < 5 || Month > 9) return false;
		if (Lat < 44.0 || Lat > 62.0 || Lon < 23.5 || Lon > 60.0) return false;
		// (the northern forest belt keeps the farmland's own air: Leningrad, the Volkhov and the Svir, Karelia, where the
		// look picker sends the taiga to Farmland; no steppe dust over their swamps and spruce)
		if (Is(ClimateAt(Lat, Lon), "taiga")) return false;
		LandField::Field Words;
		Words.Trial = Trial;
		return Words.Tried("eastgold");
	}

	/** The day's air over a look (AirOf), the east's summer its own where bEastGold (EastGold). */
	static Air AirFor(Look L, double SnowLying, bool bEastGold)
	{
		Air A;
		auto Ink = [](double* To, double R, double G, double B) { To[0] = R; To[1] = G; To[2] = B; };
		// (the art director's starting grades, one per ground, art-director/battles/theatres-sheet-rulings-1122.md item 1:
		// darks, middles, contrast, stops, toe and the gain's red and blue; Normandy's stays as passed; a recording's own
		// sky.grade stands over the first four)
		auto Grade = [&A](double D, double M, double C, double St, double T, double R, double B)
		{
			A.Grade[0] = D;
			A.Grade[1] = M;
			A.Grade[2] = R;
			A.Grade[3] = B;
			A.Contrast = C;
			A.Stops = St;
			A.Toe = T;
		};
		// (each haze's hue and sight from the art director's passed sets, battle-models/<region>/sets/<look>.json: the hue
		// taken at about the bocage's brightness, which she passed in the game; the thickness from its sight, the bocage's
		// 0.0069 seeing some 3,500 m)
		switch (L)
		{
		case Look::Desert:
			// (the desert's noon: dust hanging pale and warm low over the plain, the far escarpment a pale band; desert.json
			// D6C9B2 at 3,400 m. Its hue half as deep since 26 December: laid over the low sky the set's own took all the
			// blue out of it, and the desert stood under a brown-grey, colourless sky)
			A.bSet = true;
			Ink(A.HazeInk, 0.81, 0.745, 0.645);
			Ink(A.HazeOvercast, 0.66, 0.61, 0.52);
			A.HazeDensity = 0.0055; // (pushed out from the set's 3,400 m to some 4,400 m on a clear day, so the escarpment's face reads at two kilometres: the art director's read, 18:30Z)
			A.SkyDust = 1.15;
			Grade(0.55, 0.66, 1.25, -0.6, 0.55, 1.02, 0.96);
			A.GradeLate = 0.70;
			// (as the dry steppe's, and from a low sun on: over bright sand the sky as the engine draws it was a slate grey lid,
			// darker than the ground, at any hour)
			A.SkyLift = 3.4;
			// (and bluer: the warm grade over the sand takes the little blue that the engine's sky has)
			A.SkyTint[0] = 0.72;
			A.SkyTint[1] = 0.96;
			A.SkyTint[2] = 1.38;
			A.Cover = 0.05; // (the desert's own clear, deep sky and hard shadows: the art director's read, 18:30Z)
			break;
		case Look::Med:
			// (drysouth.json: a blue-grey haze, B3BFCC at 2,400 m; the hills behind fade in steps)
			A.bSet = true;
			Ink(A.HazeInk, 0.61, 0.70, 0.81);
			Ink(A.HazeOvercast, 0.52, 0.55, 0.58);
			A.HazeDensity = 0.0051; // (a clear day's, some 4,700 m, as the desert's: the art director's first read of 22 November; a hazy or sirocco day's 2,400 m is 0.0101)
			A.SkyDust = 0.85;
			Grade(0.50, 0.58, 1.35, -0.5, 0.55, 1.02, 0.97);
			// (the summer sky of the south: as the farmland's, and a little bluer, since the warm grade takes some of it. Without it
			// the gaps between Algiers' clouds were near black under a noon sun)
			A.SkyLift = 3.2;
			A.SkyTint[0] = 0.86;
			A.SkyTint[1] = 0.98;
			A.SkyTint[2] = 1.18;
			break;
		case Look::Jungle:
			// (jungle.json: a grey-green steam, 8E9A8C at 2,500 m; its wet season's 1,400 m is the weather's to thicken)
			A.bSet = true;
			Ink(A.HazeInk, 0.54, 0.64, 0.52);
			Ink(A.HazeOvercast, 0.48, 0.54, 0.48);
			A.HazeDensity = 0.0097;
			A.SkyDust = 0.5;
			Grade(0.60, 0.66, 1.15, -0.2, 0.45, 1.0, 1.0);
			A.SkyLift = 3.2; // (as the farmland's: no night sky between the clouds at noon)
			break;
		case Look::Island:
			A.bSet = true;
			Ink(A.HazeInk, 0.70, 0.76, 0.80);
			Ink(A.HazeOvercast, 0.56, 0.60, 0.62);
			A.HazeDensity = 0.0062;
			A.SkyDust = 0.5;
			Grade(0.60, 0.66, 1.15, -0.2, 0.45, 1.0, 1.0); // (the Pacific islands take the jungle's)
			A.SkyLift = 3.2; // (as the farmland's: no night sky between the clouds at noon)
			break;
		case Look::Farmland:
			A.bSet = true;
			A.SkyLift = 3.2; // (the art director on 849c1bc1: Voronezh's zenith 63,71,85 under a sun 52 degrees up)
			if (bEastGold)
			{
				// (the east's summer on trial "eastgold" (EastGold): Normandy's grade and haze washed its ripe strips to a
				// near-blown cream, the art director's Voronezh read (236,228,195 against her gold). The summer steppe's dust
				// hanging warm over the corn: the east set's steppe.json, C2B99E at 4,200 m, its own hue (linear red over
				// green 1.11, blue over green 0.71, by the 2.2 power the desert's and the Med's inks keep) at about the
				// bocage's brightness. In the cloud painter, blue over green: the far band 0.98 to 0.83, the near woods 0.94 to
				// 0.71, the sky 1.06 to 1.01; the yellower 0.41 first tried for blue took them to 0.79, an olive 0.66 and a
				// grey 0.99 (the art director's mend, 25 November), and the plain grey-warm 0.70,0.68,0.62 hardly warmed the
				// band (0.92). A little more dust in the sky; her T2 grade as ruled (the look bible's T2 row,
				// theatres-sheet-rulings-1122.md item 1: middles 0.55, darks 0.50, contrast 1.35, half a stop down, toe 0.55,
				// red 1.01 and blue 0.99), which keeps more of the gold in the middle tones than Normandy's 0.48)
				Ink(A.HazeInk, 0.73, 0.66, 0.47);
				A.HazeDensity = 0.0058;
				A.SkyDust = 0.8;
				Grade(0.50, 0.55, 1.35, -0.5, 0.55, 1.01, 0.99);
			}
			break;
		case Look::Rice:
			// (monsoon.json's A0A898 at 3,500 m: a damp grey-green haze over the paddies, the hills behind in steps; a
			// grade between the jungle's and the bocage's, a little more contrast than the jungle's steam)
			A.bSet = true;
			Ink(A.HazeInk, 0.62, 0.66, 0.60);
			Ink(A.HazeOvercast, 0.52, 0.54, 0.52);
			A.HazeDensity = 0.0062;
			A.SkyDust = 0.8;
			Grade(0.55, 0.62, 1.25, -0.35, 0.5, 1.0, 1.0);
			A.SkyLift = 4.6; // (a damp summer's sky is pale to its top: lifted no more than the farmland's, 3.2, it stood slate blue between the clouds)
			break;
		case Look::America:
			// (the farm belt's summer: a clear blue-grey continental haze over the corn, the sight long; more contrast
			// than the bocage's, the gain a touch warm)
			A.bSet = true;
			Ink(A.HazeInk, 0.66, 0.70, 0.76);
			Ink(A.HazeOvercast, 0.54, 0.56, 0.58);
			A.HazeDensity = 0.0045;
			A.SkyDust = 0.7;
			Grade(0.52, 0.60, 1.3, -0.45, 0.55, 1.01, 0.98);
			A.SkyLift = 3.2; // (as the farmland's: no night sky between the clouds at noon)
			break;
		case Look::Plain:
			// (dryplain.json's C4B898 at 4,000 m: the loess's dust in the air, a warm yellow haze over the plain; a grade
			// a little warm, more contrast than the rice country's)
			A.bSet = true;
			Ink(A.HazeInk, 0.77, 0.72, 0.60);
			Ink(A.HazeOvercast, 0.62, 0.60, 0.55);
			A.HazeDensity = 0.006;
			A.SkyDust = 1.0;
			Grade(0.53, 0.62, 1.28, -0.5, 0.55, 1.02, 0.97);
			A.SkyLift = 3.2; // (as the farmland's: no night sky between the clouds at noon)
			break;
		case Look::City:
			// (a city fought over: smoke from its fires and brick dust hanging in the streets, a grey-brown haze that
			// takes the far blocks down to shapes within a kilometre and a half; the grade dark and hard, the colour held
			// down, the gain a touch warm, the art director's T4 burnt shells)
			A.bSet = true;
			Ink(A.HazeInk, 0.62, 0.60, 0.56);
			Ink(A.HazeOvercast, 0.52, 0.51, 0.49);
			A.HazeDensity = 0.0072; // (some 3,300 m: the smoke and the brick dust take the far blocks down to shapes, the landmark still read)
			A.SkyDust = 0.9;
			Grade(0.50, 0.55, 1.35, -0.55, 0.55, 1.02, 0.97);
			// (as the farmland's and a little less: the smoke of a city's fires; Malta's and Panama's noon stood under a night sky,
			// and Holland's autumn under navy grey, so half as blue again as the open country's tint)
			A.SkyLift = 3.0;
			A.SkyTint[0] = 0.90;
			A.SkyTint[1] = 0.99;
			A.SkyTint[2] = 1.12;
			break;
		case Look::Dry:
			// (the high continental air of Mongolia in summer: clear and dry, a pale blue-grey haze and a little dust, the
			// sight long, some 8,500 m (the art director's Khalkhin Gol read: a third less haze, so the Khalkha bluffs carry);
			// her summer steppe grade)
			A.bSet = true;
			Ink(A.HazeInk, 0.68, 0.70, 0.72);
			Ink(A.HazeOvercast, 0.55, 0.56, 0.57);
			A.HazeDensity = 0.0028;
			A.SkyDust = 0.8;
			Grade(0.50, 0.55, 1.35, -0.5, 0.55, 1.01, 0.99);
			A.GradeLate = 0.62;
			A.SkyLift = 3.2; // (the art director on 849c1bc1: Baghdad's zenith 50,59,74 under a sun 61 degrees up)
			A.SkyTint[0] = 0.78;
			A.SkyTint[1] = 0.97;
			A.SkyTint[2] = 1.28;
			break;
		default:
			// (the bocage and the open steppe: Normandy's air as passed, but no night sky over them by day either)
			A.SkyLift = 2.8;
			break;
		}
		// (the engine's sky is a violet slate under the battle's warm grade; a summer's day is blue. The desert's, the dry
		// steppe's and the south's own tints stand, and a damp country's sky is milk by itself)
		if (A.SkyTint[0] == 1.0 && L != Look::Rice && L != Look::Jungle && L != Look::City)
		{
			A.SkyTint[0] = 0.86;
			A.SkyTint[1] = 0.99;
			A.SkyTint[2] = 1.16;
		}
		if (SnowLying > 0.3)
		{
			// (cold air: the haze grey-blue and thicker, the colour held down, the blue a little up)
			A.bSet = true;
			const double K = Smooth(0.3, 0.8, SnowLying);
			// (the east sets' winter haze, C9CDD1 at 1,800 m)
			A.HazeInk[0] = Lerp(A.HazeInk[0], 0.75, K);
			A.HazeInk[1] = Lerp(A.HazeInk[1], 0.78, K);
			A.HazeInk[2] = Lerp(A.HazeInk[2], 0.82, K);
			A.HazeOvercast[0] = Lerp(A.HazeOvercast[0], 0.62, K);
			A.HazeOvercast[1] = Lerp(A.HazeOvercast[1], 0.64, K);
			A.HazeOvercast[2] = Lerp(A.HazeOvercast[2], 0.68, K);
			A.HazeDensity = Lerp(A.HazeDensity, 0.0134, K);
			A.SkyDust = Lerp(A.SkyDust, 0.45, K);
			// (the art director's winter grade: snow lit 220-235 with blue over green 1.02-1.05, its shade blue-grey)
			A.Grade[0] = Lerp(A.Grade[0], 0.45, K);
			A.Grade[1] = Lerp(A.Grade[1], 0.50, K);
			A.Grade[2] = Lerp(A.Grade[2], 0.99, K);
			A.Grade[3] = Lerp(A.Grade[3], 1.03, K);
			A.Contrast = Lerp(A.Contrast, 1.30, K);
			A.Stops = Lerp(A.Stops, -0.7, K);
			A.Toe = Lerp(A.Toe, 0.55, K);
			// (and its sky from a low sun on, as the desert's: snow is as bright a ground as sand, a winter sun hardly climbs over
			// 25 degrees where it lies, and winter has clear days since 26 December)
			A.SkyLift = Lerp(A.SkyLift, 3.0, K);
			A.SkyTint[0] = Lerp(A.SkyTint[0], 0.84, K);
			A.SkyTint[1] = Lerp(A.SkyTint[1], 0.98, K);
			A.SkyTint[2] = Lerp(A.SkyTint[2], 1.20, K);
		}
		// (the farm belt's winter air dry and clear: the windbreaks and the elevator carry over the snow)
		if (L == Look::America) A.HazeDensity = std::min(A.HazeDensity, 0.0072);
		return A;
	}

	Air AirOf(Look L, double SnowLying) { return AirFor(L, SnowLying, false); }

	double DryEarth(Look L, double SnowLying, int Month)
	{
		// (January to December. Italy and Greece: dry from June to September; Mongolia and Iran: from spring to autumn; north
		// China and the Punjab: dry but for the rains of July and August)
		constexpr double South[12] = { 0.0, 0.0, 0.1, 0.25, 0.5, 0.85, 1.0, 1.0, 0.9, 0.45, 0.1, 0.0 };
		constexpr double Steppe[12] = { 0.3, 0.3, 0.4, 0.7, 0.8, 0.9, 0.9, 0.9, 0.9, 0.7, 0.4, 0.3 };
		constexpr double Loess[12] = { 0.6, 0.6, 0.8, 0.9, 0.9, 0.8, 0.3, 0.25, 0.5, 0.8, 0.8, 0.6 };
		const double* Of = L == Look::Med ? South : L == Look::Dry ? Steppe : L == Look::Plain ? Loess : nullptr;
		return Of ? Of[std::clamp(Month, 1, 12) - 1] * (1.0 - Smooth(0.05, 0.3, SnowLying)) : 0.0;
	}

	Air AirOf(Look L, double SnowLying, double Lat, double Lon, int Month, const std::string& Trial)
	{
		Air A = AirFor(L, SnowLying, EastGold(L, SnowLying, Lat, Lon, Month, Trial));
		// (the desert in full sun stopped down, as a cameraman stops down for sand: on the Mac the key and the sky's light
		// put bright sand at the top of the film's curve, where it lost its colour (217,206,184 for a paint of 177,158,116,
		// and pale vehicles with it; the art director's gate fault 1 and her ask of 25 November: half a stop first, never
		// more than one in all). The desert's fields only, on trial "desertstop"; its target on the Mac in full sun: sand
		// L 180 to 190 with red over green 1.12 or more, the darkest tenth of the frame no lower than L 20)
		if (L == Look::Desert && SnowLying <= 0.3)
		{
			LandField::Field Words;
			Words.Trial = Trial;
			if (Words.Tried("desertstop"))
			{
				A.Stops -= 0.5;
			}
		}
		// (an island's beach the same way, and milder: its fields run at -0.2 stops under a brighter sky than the
		// desert's, so sunlit sand washes pale too, but its palms and jungle must not go dark. A third of a stop, to
		// -0.5 and never past -0.7 (the art director's ask of 25 November), on trial "islandstop"; its target on the
		// Mac: sunlit sand L 185 to 200, the darkest tenth of the frame L 20 or more, under 30% of the frame dark)
		if (L == Look::Island && SnowLying <= 0.3)
		{
			LandField::Field Words;
			Words.Trial = Trial;
			if (Words.Tried("islandstop"))
			{
				A.Stops -= 0.3;
			}
		}
		return A;
	}

	// ------------------------------------------------------------------ a region's plain answers

	double Region::Rolling(double X, double Y, double MeanZ) const
	{
		return MeanZ + 14.0 * Fbm(X, Y, 2600.0, 3, Seed ^ 0xB1) + 4.0 * Fbm(X, Y, 700.0, 2, Seed ^ 0xB2);
	}

	LandField::Lies LiesOfWord(const char* Word)
	{
		using LandField::Lies;
		const std::string W = Word ? Word : "";
		for (const char* K : { "wheat", "winter wheat", "spring corn", "oats", "rye", "strips", "gaoliang", "jowar", "millet", "bajra", "mustard" })
			if (W == K) return Lies::Standing;
		if (W == "stubble") return Lies::Swaths;
		if (W == "plough" || W == "ploughed") return Lies::Ploughed;
		for (const char* K : { "corn", "roots", "soybeans", "pulses", "dry field" })
			if (W == K) return Lies::Planted;
		return Lies::None;
	}

	int Region::DrawStep() const
	{
		// (the budget's steps: the jungle a step nearer, the temperate woods two, the northern forest three, olives on a
		// mountain four; the desert, the dry steppe, the hills' olives and the islands GS9's own)
		switch (Which())
		{
		case Look::Jungle: return 1;
		case Look::Rice: return 1;
		case Look::America: return 2;
		case Look::Plain: return 1;
		case Look::Farmland: return Fd.Lat > 55.0 ? 3 : 2;
		case Look::Med: return Fd.Terrain.find("mount") != std::string::npos ? 4 : 0;
		default: return 0;
		}
	}

	void Region::KitPlain(int Slot, LandField::BaseMesh& M) const
	{
		// (a plain grey box a little taller than a man: the kit is what is meant to be seen, and a missing file is said)
		(void)Slot;
		M.Near = LandField::Mesh();
		Writer W(M.Near);
		W.Box(0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 0.0, Rgb(150, 146, 136));
		M.Far = M.Near;
		M.FarFrom = 200.0f;
		M.Radius = 1.4f;
		M.Height = 2.0f;
	}

	Tone Snow::Over(const Tone& C, const Spot& S) const
	{
		(void)S;
		return Mixed(C, Rgb(226, 230, 236), Cover);
	}
	void Snow::Leafless(LandField::Base B, LandField::BaseMesh& M) const
	{
		(void)B;
		(void)M;
	}
	Tone Snow::OverFar(const Tone& C, const Spot& S, bool bWoods) const
	{
		(void)S;
		return Mixed(C, Rgb(220, 224, 232), bWoods ? 0.3 * Cover : Cover);
	}
	bool Snow::Clutter(LandField::Placed& P, const Spot& S) const
	{
		(void)P;
		(void)S;
		return Unit(Hash(Seed, static_cast<uint64_t>(std::lround(P.X * 7.0)), static_cast<uint64_t>(std::lround(P.Y * 7.0)))) > Cover;
	}
	void Snow::Base(LandField::Base B, LandField::BaseMesh& M) const
	{
		(void)B;
		(void)M;
	}
	void Snow::Built(LandField::Mesh& M) const
	{
		for (size_t K = 0; K < M.Colours.size(); ++K)
			if (M.Normals.size() > 3 * K + 2 && M.Normals[3 * K + 2] > 0.55f)
			{
				const Tone C{ double(M.Colours[K].R), double(M.Colours[K].G), double(M.Colours[K].B) };
				M.Colours[K] = Byte(Mixed(C, Rgb(228, 232, 238), Cover));
			}
	}

	bool KitWanted(const LandField::Field& F, std::string& OutFolder, std::vector<std::string>& OutNames, int Part)
	{
		OutFolder.clear();
		OutNames.clear();
		if (F.Steppe.bOn) return false;
		const std::unique_ptr<Region> R = Make(Pick(F), F, F.Seed);
		if (!R) return false;
		std::vector<std::string> Folders; // (in the order their first slots come)
		for (int K = 0; K < LandField::KitSlots; ++K)
		{
			const char* const Name = R->KitName(K);
			const std::string From = Name && !R->KitBuilt(K) ? R->KitFolder(K) : "";
			if (From.empty()) continue;
			const size_t Which = static_cast<size_t>(std::find(Folders.begin(), Folders.end(), From) - Folders.begin());
			if (Which == Folders.size()) Folders.push_back(From);
			if (static_cast<int>(Which) != Part) continue;
			OutFolder = From;
			if (std::find(OutNames.begin(), OutNames.end(), Name) == OutNames.end()) OutNames.push_back(Name);
		}
		return !OutNames.empty();
	}

	std::unique_ptr<Region> Make(Look L, const LandField::Field& F, uint64_t S)
	{
		switch (L)
		{
		case Look::Desert: return MakeDesert(F, S);
		case Look::Med: return MakeMed(F, S);
		case Look::Jungle: return MakeTropic(F, S, false);
		case Look::Island: return MakeTropic(F, S, true);
		case Look::Farmland: return MakeFarm(F, S);
		case Look::Dry: return MakeDry(F, S);
		case Look::Rice: return MakeAsia(F, S);
		case Look::America: return MakeAmerica(F, S);
		case Look::Plain: return MakePlain(F, S);
		case Look::City: return MakeCity(F, S);
		default: return nullptr;
		}
	}

	std::unique_ptr<Snow> MakeSnow(double Cover, Look L, uint64_t S)
	{
		if (!(Cover > 0.02)) return nullptr;
		return MakeSnowCover(std::min(1.0, Cover), L, S);
	}

	std::unique_ptr<Snow> MakeSnow(double Cover, Look L, uint64_t S, const LandField::Field& F)
	{
		if (!(Cover > 0.02)) return nullptr;
		return MakeSnowCover(std::min(1.0, Cover), L, S, !F.Trial.empty() && F.Tried("wintergrass"), !F.Trial.empty() && F.Tried("gritty"));
	}

	// ------------------------------------------------------------------ the writer

	uint32_t Writer::Vert(double X, double Y, double Z, double NX, double NY, double NZ, const Tone& C)
	{
		M.Positions.insert(M.Positions.end(), { static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Z) });
		M.Normals.insert(M.Normals.end(), { static_cast<float>(NX), static_cast<float>(NY), static_cast<float>(NZ) });
		M.Colours.push_back(Byte(C));
		// (what it is made of, where anything of the mesh says so)
		if (C.Made != LandField::OfNone || !M.Marks.empty())
		{
			M.Marks.resize(M.Colours.size() - 1, LandField::OfNone);
			M.Marks.push_back(C.Made);
		}
		return static_cast<uint32_t>(M.Colours.size() - 1);
	}

	void Writer::Tri(uint32_t A, uint32_t B, uint32_t C) { M.Triangles.insert(M.Triangles.end(), { A, B, C }); }

	void Writer::Box(double CX, double CY, double CZ, double HX, double HY, double HZ, double Yaw, const Tone& C, bool bUnder)
	{
		const double Ca = std::cos(Yaw), Sa = std::sin(Yaw);
		auto P = [&](double U, double V, double W, double Out[3]) {
			Out[0] = CX + U * HX * Ca - V * HY * Sa;
			Out[1] = CY + U * HX * Sa + V * HY * Ca;
			Out[2] = CZ + W * HZ;
		};
		// (each face its own four points, lit flat: x+, x-, y+, y-, top, and the underside if asked)
		const double Faces[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
		for (int F = 0; F < (bUnder ? 6 : 5); ++F)
		{
			const double* N = Faces[F];
			// two axes across the face, chosen so that (A x B) points along N
			double A[3] = { 0, 0, 0 }, B[3] = { 0, 0, 0 };
			if (N[0] != 0.0) { A[1] = N[0]; B[2] = 1.0; }
			else if (N[1] != 0.0) { A[2] = 1.0; B[0] = N[1]; }
			else { A[0] = 1.0; B[1] = N[2]; }
			uint32_t Id[4];
			const double Corners[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
			const double WNX = N[0] * Ca - N[1] * Sa, WNY = N[0] * Sa + N[1] * Ca, WNZ = N[2];
			for (int K = 0; K < 4; ++K)
			{
				double Q[3];
				P(N[0] + A[0] * Corners[K][0] + B[0] * Corners[K][1], N[1] + A[1] * Corners[K][0] + B[1] * Corners[K][1], N[2] + A[2] * Corners[K][0] + B[2] * Corners[K][1], Q);
				Id[K] = Vert(Q[0], Q[1], Q[2], WNX, WNY, WNZ, C);
			}
			Tri(Id[0], Id[1], Id[2]);
			Tri(Id[0], Id[2], Id[3]);
		}
	}

	void Writer::Blade(double X0, double Y0, double Z0, double X1, double Y1, double Z1, double Width, const Tone& Foot, const Tone& Tip)
	{
		// across the blade: level, square to its run seen from above
		double AX = -(Y1 - Y0), AY = X1 - X0;
		const double L = std::hypot(AX, AY);
		if (L < 1e-9) { AX = 1.0; AY = 0.0; }
		else { AX /= L; AY /= L; }
		const double H = 0.5 * Width;
		// its face's normal: across x up the blade, leaning to the light
		const double UX = X1 - X0, UY = Y1 - Y0, UZ = Z1 - Z0;
		double NX = AY * UZ - 0.0 * UY, NY = 0.0 * UX - AX * UZ, NZ = AX * UY - AY * UX;
		const double NL = std::sqrt(NX * NX + NY * NY + NZ * NZ);
		if (NL > 1e-9) { NX /= NL; NY /= NL; NZ /= NL; }
		NZ = std::fabs(NZ) + 0.6; // (lit as grass is: from above, both faces)
		const double NN = std::sqrt(NX * NX + NY * NY + NZ * NZ);
		NX /= NN; NY /= NN; NZ /= NN;
		// Each face its own points, its normal leaning out of its own side: a face seen from behind is lit as its front
		// (its normal turned toward the eye), so the back face given the front's normal had it turned down, and drew
		// near black (the art director's black triangles on leaves, 22 November).
		const uint32_t A = Vert(X0 - AX * H, Y0 - AY * H, Z0, NX, NY, NZ, Foot);
		const uint32_t B = Vert(X0 + AX * H, Y0 + AY * H, Z0, NX, NY, NZ, Foot);
		const uint32_t C = Vert(X1, Y1, Z1, NX, NY, NZ, Tip);
		Tri(A, B, C);
		const uint32_t BA = Vert(X0 - AX * H, Y0 - AY * H, Z0, -NX, -NY, NZ, Foot);
		const uint32_t BB = Vert(X0 + AX * H, Y0 + AY * H, Z0, -NX, -NY, NZ, Foot);
		const uint32_t BC = Vert(X1, Y1, Z1, -NX, -NY, NZ, Tip);
		Tri(BB, BA, BC);
	}

	void Writer::Bead(double X, double Y, double Z, double Rad, double Tall, const Tone& Top, const Tone& Foot)
	{
		constexpr int Round = 6;
		const uint32_t T = Vert(X, Y, Z + 0.5 * Tall, 0.0, 0.0, 1.0, Top);
		const uint32_t B = Vert(X, Y, Z - 0.5 * Tall, 0.0, 0.0, -1.0, Foot);
		uint32_t Ring[Round];
		for (int K = 0; K < Round; ++K)
		{
			const double A = 2.0 * 3.14159265358979 * K / Round, CA = std::cos(A), SA = std::sin(A);
			Ring[K] = Vert(X + Rad * CA, Y + Rad * SA, Z, CA, SA, 0.0, Mixed(Foot, Top, 0.55));
		}
		for (int K = 0; K < Round; ++K)
		{
			Tri(T, Ring[K], Ring[(K + 1) % Round]);
			Tri(B, Ring[(K + 1) % Round], Ring[K]);
		}
	}

	void Writer::Rock(double CX, double CY, double Radius, double Height, uint64_t RockSeed, const Tone& Lit, const Tone& Under)
	{
		// a ball of 6 rings by 8 round, squashed to its height, its foot sunk a little, each point pushed in or out
		constexpr int Rings = 5, Round = 8;
		std::vector<uint32_t> Id;
		const uint32_t Top = Vert(CX, CY, Height, 0, 0, 1, Lit);
		for (int R = 1; R <= Rings; ++R)
		{
			const double Phi = 0.5 * Pi * R / Rings; // 0 at the top to pi/2 at the foot
			for (int K = 0; K < Round; ++K)
			{
				const double Th = 2.0 * Pi * K / Round;
				const double Push = 0.8 + 0.4 * Unit(Hash(RockSeed, static_cast<uint64_t>(R), static_cast<uint64_t>(K)));
				const double X = std::sin(Phi) * std::cos(Th), Y = std::sin(Phi) * std::sin(Th), Z = std::cos(Phi);
				const Tone C = Mixed(Under, Lit, Z);
				Id.push_back(Vert(CX + Radius * Push * X, CY + Radius * Push * Y, -0.15 * Height + 1.15 * Height * Z * Push, X, Y, Z, C));
			}
		}
		for (int K = 0; K < Round; ++K) Tri(Top, Id[static_cast<size_t>(K)], Id[static_cast<size_t>((K + 1) % Round)]);
		for (int R = 0; R + 1 < Rings; ++R)
			for (int K = 0; K < Round; ++K)
			{
				const uint32_t A = Id[static_cast<size_t>(R * Round + K)], B = Id[static_cast<size_t>(R * Round + (K + 1) % Round)];
				const uint32_t C = Id[static_cast<size_t>((R + 1) * Round + (K + 1) % Round)], D = Id[static_cast<size_t>((R + 1) * Round + K)];
				Tri(A, D, C);
				Tri(A, C, B);
			}
	}

	void Writer::Stone(double CX, double CY, double Radius, double Height, double Sunk, uint64_t StoneSeed, const Tone& Lit, const Tone& Under, int Rings, int Round)
	{
		// What a ball keeps where a dozen planes have cut it: how far out it reaches each way is the nearest plane's say.
		constexpr int Cuts = 13;
		struct Cut
		{
			double X, Y, Z, Off;
		};
		const auto Roll = [StoneSeed](int A, int B) { return Unit(Hash(StoneSeed, 0x57ull + static_cast<uint64_t>(A), static_cast<uint64_t>(B))); };
		Cut By[Cuts];
		for (int K = 0; K < Cuts; ++K)
		{
			const double Z = 1.0 - 2.0 * (K + 0.25 + 0.5 * Roll(K, 0)) / Cuts, Th = 2.39996 * K + 1.1 * (Roll(K, 1) - 0.5), Flat = std::sqrt(std::max(0.0, 1.0 - Z * Z));
			By[K] = Cut{ Flat * std::cos(Th), Flat * std::sin(Th), Z, 0.62 + 0.34 * Roll(K, 2) };
		}
		const auto At = [&](int R, int K, double Out[3])
		{
			const double Phi = Pi * R / Rings, Th = 2.0 * Pi * (K % Round) / Round, X = std::sin(Phi) * std::cos(Th), Y = std::sin(Phi) * std::sin(Th), Z = std::cos(Phi);
			double Far = 1.25;
			for (const Cut& C : By)
			{
				const double Toward = C.X * X + C.Y * Y + C.Z * Z;
				if (Toward > 1e-3) Far = std::min(Far, C.Off / Toward);
			}
			Out[0] = CX + Radius * Far * X;
			Out[1] = CY + Radius * Far * Y;
			Out[2] = Height * (0.5 + 0.62 * Far * Z - Sunk);
		};
		int Many = 0;
		const auto Face = [&](const double A[3], const double B[3], const double C[3])
		{
			if (std::max({ A[2], B[2], C[2] }) < -0.01) return; // (all in the earth)
			double N[3] = { (B[1] - A[1]) * (C[2] - A[2]) - (B[2] - A[2]) * (C[1] - A[1]), (B[2] - A[2]) * (C[0] - A[0]) - (B[0] - A[0]) * (C[2] - A[2]), (B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0]) };
			const double L = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
			if (L < 1e-12) return;
			for (double& V : N) V /= L;
			// (faces of one cut are one tone, or nearly: their number is the way they look, by steps)
			const uint64_t Of = Hash(StoneSeed, static_cast<uint64_t>(std::lround(4.0 * N[0]) + 8), static_cast<uint64_t>((std::lround(4.0 * N[1]) + 8) * 32 + std::lround(4.0 * N[2]) + 8));
			const double Own = 0.86 + 0.26 * Unit(Of) + 0.05 * (Roll(++Many, 5) - 0.5);
			const Tone Grey = Varied(Mixed(Under, Lit, std::clamp(0.45 + 0.6 * N[2], 0.0, 1.0)), Own, 0.0);
			const Tone Lichen = Rgb(178, 174, 142), Soil = Varied(Under, 0.78, 0.05);
			const double Grown = N[2] > 0.35 && Unit(Of >> 7) > 0.62 ? 0.4 : 0.0;
			uint32_t Id[3];
			int K = 0;
			for (const double* P : { A, B, C }) Id[K++] = Vert(P[0], P[1], P[2], N[0], N[1], N[2], Mixed(Soil, Mixed(Grey, Lichen, Grown), std::clamp(0.25 + P[2] / (0.3 * Height), 0.0, 1.0)));
			Tri(Id[0], Id[1], Id[2]);
		};
		for (int R = 0; R < Rings; ++R)
			for (int K = 0; K < Round; ++K)
			{
				double A[3], B[3], C[3], D[3];
				At(R, K, A);
				At(R, K + 1, B);
				At(R + 1, K, C);
				At(R + 1, K + 1, D);
				if (R + 1 < Rings) Face(A, C, D);
				if (R > 0) Face(A, D, B);
			}
	}

	void Without(LandField::BaseMesh& M, const Tone& Of)
	{
		for (LandField::Mesh* Each : { &M.Near, &M.Mid, &M.Far })
		{
			const auto Is = [Each, &Of](uint32_t P) {
				const LandField::Rgb8& C = Each->Colours[P];
				return std::fabs(C.R - Of.R) <= 5.0 && std::fabs(C.G - Of.G) <= 5.0 && std::fabs(C.B - Of.B) <= 5.0;
			};
			std::vector<uint32_t> Left;
			Left.reserve(Each->Triangles.size());
			for (size_t T = 0; T + 2 < Each->Triangles.size(); T += 3)
			{
				const uint32_t* const Tri = &Each->Triangles[T];
				if (!Is(Tri[0]) || !Is(Tri[1]) || !Is(Tri[2])) Left.insert(Left.end(), Tri, Tri + 3);
			}
			Each->Triangles.swap(Left);
		}
	}

	void ThornBush(LandField::BaseMesh& M, uint64_t BushSeed, const Tone& Foot, const Tone& Leaf)
	{
		M.Near = LandField::Mesh();
		M.Mid = LandField::Mesh();
		M.Far = LandField::Mesh();
		M.Cards = LandField::Mesh();
		M.Sprigs = LandField::Mesh();
		Writer W(M.Near), Cards(M.Cards);
		const auto Roll = [BushSeed](int A, int B) { return Unit(Hash(BushSeed, static_cast<uint64_t>(A), static_cast<uint64_t>(B))); };
		// (it is lower to one side: nothing out there grows round. What lies under it is the ground's own picture's)
		const double Side = 2.0 * Pi * Roll(1, 0);
		const auto Out = [&](double A) { return 1.0 + 0.16 * std::cos(A - Side) + 0.09 * std::sin(3.0 * A + 2.0 * Side); };
		// (its wood: grey stems that fan from the root and fork twice, thin as pencils, bare where the goats have been. A stem
		// is two blades across one another, so that it is there from every side)
		const Tone Bark = Mixed(Foot, Rgb(126, 114, 96), 0.55), Dry = Mixed(Leaf, Rgb(176, 162, 136), 0.65);
		const auto Stick = [&W](double X0, double Y0, double Z0, double X1, double Y1, double Z1, double Wide, const Tone& From, const Tone& To) {
			W.Blade(X0, Y0, Z0, X1, Y1, Z1, Wide, From, To);
			// (across it, standing: seen from the side, where the blade is a line)
			const double H = 0.5 * Wide, L = std::hypot(X1 - X0, Y1 - Y0) + 1e-9, NX = -(Y1 - Y0) / L, NY = (X1 - X0) / L;
			for (const double S : { 1.0, -1.0 })
			{
				const uint32_t A = W.Vert(X0, Y0, Z0 - H, 0.3 * S * NX, 0.3 * S * NY, 0.95, From), B = W.Vert(X1, Y1, Z1 - 0.3 * H, 0.3 * S * NX, 0.3 * S * NY, 0.95, To), C = W.Vert(X0, Y0, Z0 + H, 0.3 * S * NX, 0.3 * S * NY, 0.95, From);
				if (S > 0.0) W.Tri(A, C, B);
				else W.Tri(A, B, C);
			}
		};
		constexpr int Stems = 13;
		for (int K = 0; K < Stems; ++K)
		{
			const double A = 2.0 * Pi * (K * 0.381966 + 0.12 * Roll(3, K)), Rise = 0.25 + 0.65 * (K + 0.5) / Stems, Flat = std::cos(Rise * 0.5 * Pi), Long = (0.62 + 0.22 * Roll(4, K)) * Out(A);
			const double X = Long * Flat * std::cos(A), Y = Long * Flat * std::sin(A), Z = 0.10 + 0.52 * Long * std::sin(Rise * 0.5 * Pi);
			Stick(0.05 * std::cos(A), 0.05 * std::sin(A), 0.0, X, Y, Z, 0.022, Varied(Bark, 0.8, 0.0), Bark);
			for (int F = 0; F < 3; ++F)
			{
				const double At = 0.55 + 0.2 * F, Turn = A + (F - 1) * 0.55 + 0.4 * (Roll(5, 8 * K + F) - 0.5), Reach = 0.26 + 0.16 * Roll(6, 8 * K + F);
				const double PX = X * At, PY = Y * At, PZ = Z * At;
				W.Blade(PX, PY, PZ, PX + Reach * Flat * std::cos(Turn), PY + Reach * Flat * std::sin(Turn), PZ + Reach * (0.30 + 0.4 * std::sin(Rise * 0.5 * Pi)), 0.012, Bark, Varied(Dry, 0.9 + 0.2 * Roll(7, 8 * K + F), 0.0));
			}
		}
		// (its leaves, small and few, on cards of the leaves' picture (T_LandLeaves' first quarter) round its outside: the
		// stems and the shade show between them. Greyer and paler above, where the sun and the dust are)
		constexpr int Many = 22;
		for (int K = 0; K < Many; ++K)
		{
			const double Up = (K + 0.5) / Many, A = 2.0 * Pi * (K * 0.381966 + 0.1 * Roll(8, K)) + Side, C = std::cos(A), S = std::sin(A), R = Out(A);
			const double Lean = 1.30 - 0.95 * Up + 0.3 * (Roll(9, K) - 0.5); // (off the upright, radians)
			const double Tall = 0.40 + 0.14 * Roll(10, K), Half = 0.5 * Tall, From = 0.36 * R * (1.0 - 0.75 * Up);
			const double UX = std::sin(Lean) * C, UY = std::sin(Lean) * S, UZ = std::cos(Lean);
			const double Turned = 0.9 * (Roll(11, K) - 0.5), RX = -S * std::cos(Turned), RY = C * std::cos(Turned), RZ = std::sin(Turned);
			const double L = 0.88 + 0.24 * Roll(12, K);
			const Tone Feet = Varied(Mixed(Foot, Leaf, 0.55), 0.95 * L, 0.0), Tips = Varied(Mixed(Leaf, Dry, 0.3 + 0.4 * Roll(13, K)), 1.16 * L, 0.0);
			constexpr double E = 0.004;
			uint32_t At[4];
			for (int Q = 0; Q < 4; ++Q)
			{
				const double Way = Q == 0 || Q == 3 ? -1.0 : 1.0, High1 = Q < 2 ? 0.0 : 1.0;
				const double PX = From * C + UX * Tall * High1 + RX * Half * Way, PY = From * S + UY * Tall * High1 + RY * Half * Way, PZ = 0.03 + 0.15 * Up + UZ * Tall * High1 + RZ * Half * Way * High1;
				const double NX = 0.9 * PX, NY = 0.9 * PY, NZ = 0.6 + PZ, NL = std::sqrt(NX * NX + NY * NY + NZ * NZ);
				At[Q] = Cards.Vert(PX, PY, std::max(0.0, PZ), NX / NL, NY / NL, NZ / NL, High1 > 0.5 ? Tips : Feet);
				M.Cards.Uvs.push_back(static_cast<float>(Way < 0.0 ? E : 0.5 - E));
				M.Cards.Uvs.push_back(static_cast<float>(High1 > 0.5 ? E : 0.5 - E));
			}
			Cards.Tri(At[0], At[1], At[2]);
			Cards.Tri(At[0], At[2], At[3]);
		}
		M.Paint = 2;
		M.FarFrom = 55.0f;
	}

	void DryStoneRing(LandField::BaseMesh& M, uint64_t RingSeed, const Tone& Pale, const Tone& Dull)
	{
		// The horseshoe: 1.8 m to the middle of its wall, open to -x over a third of the way round, the wall 0.7 m thick at
		// its foot and 0.45 at the top, chest high to a kneeling man.
		constexpr double Mean = 1.8, Open = 2.15, Tall = 0.92; // (Open: how far round it goes to either side of +x, radians)
		const auto Roll = [RingSeed](int A, int B) { return Unit(Hash(RingSeed, static_cast<uint64_t>(A), static_cast<uint64_t>(B))); };
		const auto Thick = [](double Z) { return 0.70 - 0.27 * std::clamp(Z / Tall, 0.0, 1.0); };
		// (its top: lower toward both ends, where it has slipped, and never level)
		const auto TopAt = [&Roll](double A) {
			const double End = std::clamp((Open - std::fabs(A)) / 0.5, 0.0, 1.0);
			return Tall * (0.42 + 0.58 * std::sqrt(End)) * (1.0 + 0.07 * std::sin(5.0 * A + 6.0 * Roll(0, 1)) + 0.05 * std::sin(11.0 * A + 6.0 * Roll(0, 2)));
		};
		// The three levels: stone by stone; the wall as one face with the stones' picture on it; the same, plainer.
		M.Near = LandField::Mesh();
		M.Mid = LandField::Mesh();
		M.Far = LandField::Mesh();
		// (one face of a stone or of the wall, its own points, turned out of From)
		const auto Face = [](Writer& W, const double (&P)[4][3], const double (&From)[3], const Tone (&Of)[4]) {
			double N[3], Mid[3];
			const double UX = P[1][0] - P[0][0], UY = P[1][1] - P[0][1], UZ = P[1][2] - P[0][2], VX = P[2][0] - P[0][0], VY = P[2][1] - P[0][1], VZ = P[2][2] - P[0][2];
			N[0] = UY * VZ - UZ * VY;
			N[1] = UZ * VX - UX * VZ;
			N[2] = UX * VY - UY * VX;
			const double L = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
			if (L < 1e-9) return;
			for (int C = 0; C < 3; ++C) Mid[C] = 0.25 * (P[0][C] + P[1][C] + P[2][C] + P[3][C]) - From[C];
			const bool bBack = N[0] * Mid[0] + N[1] * Mid[1] + N[2] * Mid[2] < 0.0;
			const double S = (bBack ? -1.0 : 1.0) / L;
			uint32_t Id[4];
			for (int K = 0; K < 4; ++K) Id[K] = W.Vert(P[K][0], P[K][1], P[K][2], S * N[0], S * N[1], S * N[2], Of[K]);
			if (bBack)
			{
				W.Tri(Id[0], Id[2], Id[1]);
				W.Tri(Id[0], Id[3], Id[2]);
			}
			else
			{
				W.Tri(Id[0], Id[1], Id[2]);
				W.Tri(Id[0], Id[2], Id[3]);
			}
		};
		// (one stone as it lies in the wall: its face a square with its corners knocked off, no two alike, a little swollen, its
		// sides running back into the wall. Along the wall, In through it: Yaw turns its face out of the wall. Lit as a stone
		// that weather has rounded, not as a box)
		int Many = 0;
		const auto Stone = [&](Writer& W, double X, double Y, double Z, double Yaw, double Long, double Deep, double High, double Tip, bool bLoose) {
			const int Own = ++Many;
			const double Ca = std::cos(Yaw), Sa = std::sin(Yaw), Red = Roll(20, Own);
			const Tone Whole = Wearing(Varied(Mixed(Dull, Pale, 0.15 + 0.8 * Roll(21, Own)), 0.94 + 0.12 * Roll(22, Own), Red > 0.85 ? 0.025 : 0.0), LandField::OfHewn);
			constexpr int Round = 8;
			double AtU[Round], AtV[Round];
			for (int K = 0; K < 4; ++K)
			{
				// (its corner K, cut off across by its own share)
				const double SU = K == 0 || K == 3 ? -1.0 : 1.0, SV = K < 2 ? -1.0 : 1.0, CutU = 0.12 + 0.55 * Roll(23, 8 * Own + K) * Roll(27, 8 * Own + K), CutV = 0.16 + 0.6 * Roll(24, 8 * Own + K) * Roll(28, 8 * Own + K), Off = 0.90 + 0.16 * Roll(25, 8 * Own + K);
				const bool bFirst = K % 2 == 0;
				AtU[2 * K] = SU * (bFirst ? Off : Off - CutU);
				AtV[2 * K] = SV * (bFirst ? Off - CutV : Off);
				AtU[2 * K + 1] = SU * (bFirst ? Off - CutU : Off);
				AtV[2 * K + 1] = SV * (bFirst ? Off : Off - CutV);
			}
			const auto Put = [&](double U, double V, double In, double NU, double NV, double NIn, const Tone& C) {
				const double PX = 0.5 * Long * U, PY = 0.5 * Deep * In, PZ = 0.5 * High * V + Tip * PX, L = std::sqrt(NU * NU + NV * NV + NIn * NIn);
				return W.Vert(X + PX * Ca - PY * Sa, Y + PX * Sa + PY * Ca, Z + PZ, (NU * Ca - NIn * Sa) / L, (NU * Sa + NIn * Ca) / L, NV / L, C);
			};
			// (each face of one normal: the walls' picture is laid by it, and one that turned from point to point drew it out in
			// stripes. Its roundness is in its tones, darker toward the joints)
			const double Swell = 0.10 + 0.22 * Roll(26, Own);
			double Off[Round];
			uint32_t Rim[Round];
			const uint32_t Middle = Put(0.12 * (Roll(29, Own) - 0.5), 0.1, -1.0 - Swell, 0.0, 0.10, -1.0, Varied(Whole, 1.06, 0.0));
			for (int K = 0; K < Round; ++K)
			{
				Off[K] = -1.0 + 0.1 * Roll(37, 8 * Own + K);
				Rim[K] = Put(AtU[K], AtV[K], Off[K], 0.0, 0.10, -1.0, Varied(Whole, 0.93 - 0.14 * (0.5 - 0.5 * AtV[K]), 0.0));
			}
			for (int K = 0; K < Round; ++K)
			{
				const int N = (K + 1) % Round;
				W.Tri(Middle, Rim[K], Rim[N]);
				// (its side there, running back into the wall: outward across this edge)
				const double NU = 0.5 * High * (AtV[N] - AtV[K]), NV = -0.5 * Long * (AtU[N] - AtU[K]);
				const Tone Edge = Varied(Whole, 0.92 + 0.06 * NV / (std::fabs(NU) + std::fabs(NV) + 1e-9), 0.0), Deeper = Varied(Edge, 0.8, 0.0);
				const uint32_t A = Put(AtU[K], AtV[K], Off[K], NU, NV, 0.0, Edge), B = Put(0.92 * AtU[K], 0.92 * AtV[K], 0.9, NU, NV, 0.0, Deeper);
				const uint32_t C = Put(0.92 * AtU[N], 0.92 * AtV[N], 0.9, NU, NV, 0.0, Deeper), D = Put(AtU[N], AtV[N], Off[N], NU, NV, 0.0, Edge);
				W.Tri(A, B, C);
				W.Tri(A, C, D);
			}
			// (its far end, for one that lies by itself or across the top; in the wall nobody sees it)
			if (!bLoose) return;
			const uint32_t End = Put(0.0, 0.0, 0.9 + Swell, 0.0, 0.10, 1.0, Whole);
			uint32_t Back[Round];
			for (int K = 0; K < Round; ++K) Back[K] = Put(0.92 * AtU[K], 0.92 * AtV[K], 0.9, 0.0, 0.10, 1.0, Varied(Whole, 0.86, 0.0));
			for (int K = 0; K < Round; ++K) W.Tri(End, Back[(K + 1) % Round], Back[K]);
		};
		Writer Near(M.Near);
		// (between the stones: what is behind them, the wall's own filling, dim but never black)
		const auto Wall = [&](Writer& W, int Steps, double In, const Tone& Foot, const Tone& Head, const Tone& Lid) {
			for (int K = 0; K < Steps; ++K)
			{
				const double A0 = -Open + 2.0 * Open * K / Steps, A1 = -Open + 2.0 * Open * (K + 1) / Steps;
				const double H0 = TopAt(A0) - In, H1 = TopAt(A1) - In, C0 = std::cos(A0), S0 = std::sin(A0), C1 = std::cos(A1), S1 = std::sin(A1);
				const double F0 = 0.5 * Thick(0.0) - In, T0 = 0.5 * Thick(H0) - In, T1 = 0.5 * Thick(H1) - In;
				const double Heart[3] = { Mean * std::cos(0.5 * (A0 + A1)), Mean * std::sin(0.5 * (A0 + A1)), 0.35 };
				for (const double S : { 1.0, -1.0 })
				{
					const double P[4][3] = { { (Mean + S * F0) * C0, (Mean + S * F0) * S0, -0.05 }, { (Mean + S * F0) * C1, (Mean + S * F0) * S1, -0.05 }, { (Mean + S * T1) * C1, (Mean + S * T1) * S1, H1 }, { (Mean + S * T0) * C0, (Mean + S * T0) * S0, H0 } };
					Face(W, P, Heart, { Foot, Foot, Head, Head });
				}
				const double P[4][3] = { { (Mean + T0) * C0, (Mean + T0) * S0, H0 }, { (Mean + T1) * C1, (Mean + T1) * S1, H1 }, { (Mean - T1) * C1, (Mean - T1) * S1, H1 }, { (Mean - T0) * C0, (Mean - T0) * S0, H0 } };
				Face(W, P, Heart, { Lid, Lid, Lid, Lid });
				for (const int End : { 0, 1 })
				{
					if (End == 0 ? K != 0 : K != Steps - 1) continue;
					const double C = End ? C1 : C0, Sn = End ? S1 : S0, H = End ? H1 : H0, T = End ? T1 : T0;
					const double Q[4][3] = { { (Mean + F0) * C, (Mean + F0) * Sn, -0.05 }, { (Mean - F0) * C, (Mean - F0) * Sn, -0.05 }, { (Mean - T) * C, (Mean - T) * Sn, H }, { (Mean + T) * C, (Mean + T) * Sn, H } };
					Face(W, Q, Heart, { Foot, Foot, Head, Head });
				}
			}
		};
		const Tone Middle = Mixed(Dull, Pale, 0.5);
		const Tone Fill = Wearing(Varied(Dull, 0.62, 0.0), LandField::OfRubble);
		Wall(Near, 22, 0.13, Fill, Fill, Wearing(Varied(Middle, 0.86, 0.0), LandField::OfRubble));
		// (the stones, course on course, on both faces and over the top; big ones at the foot; each course starts on its own)
		for (const double S : { 1.0, -1.0 })
		{
			double Z = 0.0;
			for (int Course = 0; Z < Tall && Course < 9; ++Course)
			{
				const double High = (0.215 - 0.014 * Course) * (0.9 + 0.2 * Roll(30, 2 * Course + (S > 0.0 ? 1 : 0)));
				double A = -Open - 0.04 + 0.1 * Roll(31, 2 * Course + (S > 0.0 ? 1 : 0));
				for (int K = 0; A < Open && K < 60; ++K)
				{
					const int Own = 1000 * (S > 0.0 ? 1 : 2) + 64 * Course + K;
					const double Long = High * (1.15 + 1.25 * Roll(32, Own)), Out = Mean + S * (0.5 * Thick(Z + 0.5 * High) - 0.11 + 0.035 * (Roll(33, Own) - 0.5));
					const double At = A + 0.5 * Long / Out;
					A += (Long + 0.012) / Out;
					if (At > Open + 0.02 || Z + 0.55 * High > TopAt(At)) continue;
					Stone(Near, Out * std::cos(At), Out * std::sin(At), Z + 0.5 * High - 0.03 + 0.03 * (Roll(38, Own) - 0.5), At + S * 0.5 * Pi + 0.22 * (Roll(34, Own) - 0.5), Long, 0.27, High * (0.94 + 0.24 * Roll(35, Own)), 0.2 * (Roll(36, Own) - 0.5), false);
				}
				Z += High * 0.95;
			}
		}
		// (flat ones across the top, and what has rolled off lying about its foot)
		for (int K = 0; K < 17; ++K)
		{
			const double A = -Open + 0.06 + (2.0 * Open - 0.12) * (K + 0.8 * Roll(40, K)) / 17.0;
			Stone(Near, (Mean + 0.1 * (Roll(41, K) - 0.5)) * std::cos(A), (Mean + 0.1 * (Roll(42, K) - 0.5)) * std::sin(A), TopAt(A) - 0.02, A + 0.5 * Pi + 0.9 * (Roll(43, K) - 0.5), 0.26 + 0.2 * Roll(44, K), 0.24 + 0.14 * Roll(45, K), 0.11 + 0.07 * Roll(46, K), 0.3 * (Roll(47, K) - 0.5), true);
		}
		for (int K = 0; K < 16; ++K)
		{
			const double A = 2.0 * Pi * Roll(50, K), Out = Roll(51, K) < 0.75 ? Mean + 0.5 + 0.6 * Roll(52, K) * Roll(53, K) : Mean - 0.5 - 0.3 * Roll(52, K), Size = 0.09 + 0.15 * Roll(54, K) * Roll(55, K);
			Stone(Near, Out * std::cos(A), Out * std::sin(A), 0.22 * Size, 2.0 * Pi * Roll(56, K), 1.5 * Size, 1.1 * Size, 0.85 * Size, 0.5 * (Roll(57, K) - 0.5), true);
		}
		const Tone Laid = Wearing(Varied(Middle, 0.93, 0.0), LandField::OfFieldstone), LaidFoot = Wearing(Varied(Middle, 0.8, 0.0), LandField::OfFieldstone), Lid = Wearing(Varied(Middle, 1.02, 0.0), LandField::OfRubble);
		{
			Writer Mid(M.Mid), Far(M.Far);
			Wall(Mid, 18, 0.0, LaidFoot, Laid, Lid);
			// (some of its cap stones, so that its top is still a broken line)
			for (int K = 0; K < 17; K += 2)
			{
				const double A = -Open + 0.06 + (2.0 * Open - 0.12) * (K + 0.8 * Roll(40, K)) / 17.0;
				Stone(Mid, Mean * std::cos(A), Mean * std::sin(A), TopAt(A) + 0.02, A + 0.5 * Pi + 0.9 * (Roll(43, K) - 0.5), 0.3 + 0.2 * Roll(44, K), 0.3, 0.14, 0.3 * (Roll(47, K) - 0.5), true);
			}
			Wall(Far, 9, 0.0, LaidFoot, Laid, Lid);
		}
		M.MidFrom = 45.0f;
	}

	void Writer::Clods(uint64_t ClodSeed, const Tone& Earth, double Lying)
	{
		uint64_t Said = 0;
		const auto U = [ClodSeed, &Said](double From, double To) { return From + (To - From) * Unit(Hash(ClodSeed, ++Said)); };
		struct P3
		{
			double X, Y, Z;
		};
		// (one flat face. The sun has dried and paled what lies open and the broken sides are damp, but never by much, nor
		// does a side turn far from the sky: its normal is mostly the ground's own, so that it takes the light as the soil
		// round it does. A lump with a dark side is a stone, and from above a hole. Its foot goes into the soil's shade. The mid
		// grey is a little warm: the ground's own grain warms the soil round it, and a lump has none.)
		const auto Face = [this, &U, &Earth, Lying](const P3& A, const P3& B, const P3& C, double Grain) {
			const double UX = B.X - A.X, UY = B.Y - A.Y, UZ = B.Z - A.Z, VX = C.X - A.X, VY = C.Y - A.Y, VZ = C.Z - A.Z;
			double NX = UY * VZ - UZ * VY, NY = UZ * VX - UX * VZ, NZ = UX * VY - UY * VX;
			const double L = std::sqrt(NX * NX + NY * NY + NZ * NZ);
			if (L < 1e-12) return;
			const double Light = (0.95 + 0.13 * Smooth(0.3, 0.9, NZ / L)) * (Grain + U(-0.04, 0.04));
			const double White = Lying * Smooth(0.45, 0.85, NZ / L);
			NX = 0.4 * NX / L;
			NY = 0.4 * NY / L;
			NZ = 0.4 * NZ / L + 0.6;
			const double N = std::sqrt(NX * NX + NY * NY + NZ * NZ);
			const uint32_t First = static_cast<uint32_t>(M.Points());
			for (const P3* P : { &A, &B, &C })
				Vert(P->X, P->Y, P->Z, NX / N, NY / N, NZ / N, Mixed(Varied(Earth, Light * (P->Z < 0.0 ? 0.8 : 1.0), 0.0), Rgb(242, 245, 250), White));
			Tri(First, First + 1, First + 2);
		};
		// a lump: five to seven corners round its foot, sunk in the ground, a smaller broken top, tilted as it rolled
		const auto Lump = [&U, &Face](double CX, double CY, double Long, double Across, double Tall) {
			constexpr int Most = 7;
			const int Round = 5 + static_cast<int>(U(0.0, 2.999));
			const double Way = U(0.0, 2.0 * Pi), Ca = std::cos(Way), Sa = std::sin(Way), LeanX = U(-0.35, 0.35), LeanY = U(-0.35, 0.35), Grain = U(0.94, 1.06);
			P3 Foot[Most], Top[Most];
			for (int K = 0; K < Round; ++K)
			{
				const double Th = 2.0 * Pi * (K + U(-0.32, 0.32)) / Round, Out = U(0.72, 1.12), In = Out * U(0.42, 0.8);
				const double X = std::cos(Th), Y = std::sin(Th), TX = In * Long * X, TY = In * Across * Y;
				Foot[K] = { CX + Out * (Ca * Long * X - Sa * Across * Y), CY + Out * (Sa * Long * X + Ca * Across * Y), -0.3 * Tall };
				Top[K] = { CX + Ca * TX - Sa * TY, CY + Sa * TX + Ca * TY, Tall * (U(0.62, 0.95) + LeanX * X + LeanY * Y) };
			}
			const P3 Crown = { CX + U(-0.2, 0.2) * Long, CY + U(-0.2, 0.2) * Across, Tall * U(0.9, 1.1) };
			for (int K = 0; K < Round; ++K)
			{
				const int N = (K + 1) % Round;
				Face(Foot[K], Foot[N], Top[N], Grain);
				Face(Foot[K], Top[N], Top[K], Grain);
				Face(Top[K], Top[N], Crown, Grain);
			}
		};
		// a crumb: three faces to a point
		const auto Crumb = [&U, &Face](double CX, double CY, double R) {
			const double Way = U(0.0, 2.0 * Pi), Tall = R * U(0.5, 0.9), Grain = U(0.93, 1.08);
			P3 Foot[3];
			for (int K = 0; K < 3; ++K)
			{
				const double Th = Way + 2.0 * Pi * (K + U(-0.2, 0.2)) / 3.0, Out = R * U(0.8, 1.25);
				Foot[K] = { CX + Out * std::cos(Th), CY + Out * std::sin(Th), -0.25 * Tall };
			}
			const P3 Tip = { CX + U(-0.4, 0.4) * R, CY + U(-0.4, 0.4) * R, Tall };
			for (int K = 0; K < 3; ++K) Face(Foot[K], Foot[(K + 1) % 3], Tip, Grain);
		};
		// (one big lump, two of middling size and two small, thrown about; most of the crumbs lie by a lump they broke from)
		static constexpr double Longs[5] = { 0.115, 0.08, 0.07, 0.045, 0.04 };
		double At[5][2];
		for (int K = 0; K < 5; ++K)
		{
			const double Far = 0.52 * std::sqrt(U(0.0, 1.0)), Way = U(0.0, 2.0 * Pi), Long = Longs[K] * U(0.85, 1.2);
			At[K][0] = Far * std::cos(Way);
			At[K][1] = Far * std::sin(Way);
			Lump(At[K][0], At[K][1], Long, Long * U(0.55, 0.85), Long * U(0.28, 0.48));
		}
		for (int K = 0; K < 22; ++K)
		{
			const bool bBy = K < 14;
			const double* By = At[K % 5];
			const double Far = bBy ? Longs[K % 5] + 0.12 * U(0.0, 1.0) : 0.62 * std::sqrt(U(0.0, 1.0)), Way = U(0.0, 2.0 * Pi);
			Crumb((bBy ? By[0] : 0.0) + Far * std::cos(Way), (bBy ? By[1] : 0.0) + Far * std::sin(Way), U(0.010, 0.026));
		}
	}
}
