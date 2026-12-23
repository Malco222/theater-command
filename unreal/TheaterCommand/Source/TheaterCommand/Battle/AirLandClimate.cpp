#include "Battle/AirLandClimate.h"

#include "Battle/WorldClimate.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace AirLandClimate
{
	namespace
	{
		inline double Clamp01(double V) { return V < 0.0 ? 0.0 : (V > 1.0 ? 1.0 : V); }
		inline double Lerp(double A, double B, double T) { return A + (B - A) * T; }
		inline double SmoothStep(double A, double B, double V)
		{
			const double T = Clamp01((V - A) / (B - A));
			return T * T * (3.0 - 2.0 * T);
		}
		inline bool Is(const char* A, const char* B) { return std::strcmp(A, B) == 0; }
		/** A colour as AirLand's Rgb makes its ink (no height). */
		inline Tone Of(const Colour& C) { return Tone{ static_cast<float>(C.R), static_cast<float>(C.G), static_cast<float>(C.B), 0.0f }; }
		/** AirLand's Over, to the bit. */
		inline Tone Over(const Tone& A, const Tone& B, double T)
		{
			const float F = static_cast<float>(Clamp01(T));
			return Tone{ A.R + (B.R - A.R) * F, A.G + (B.G - A.G) * F, A.B + (B.B - A.B) * F, A.H + (B.H - A.H) * F };
		}

		// Each climate's four seasons, winter (December to February) first, as the north has them; a month between two
		// takes some of both. The colours are the ground as it is seen from 7 to 8 km up in the day's light, kept in
		// the range of AirLand's north (its art director's rounds) so that the climates sit together, and set by what the
		// record says each country grew and when (when the rice is flooded, green, ripe and cut; when the grass cures):
		// a first round for the art director to judge on the Mac's pictures, not his passed values.
		// Slots keep their place in the painter (AirLand's Farmland picks a field's crop from the seven by the shares):
		// what a slot holds is the climate's own crop, said by each table.

		/** North: the north German plain (AirLand's since round 1, the art director's rounds of 20 November 2026). */
		const Paint NorthFour[4] = {
			// winter (December to February; the art director, 20 November 19:31Z: the north German plain in December is
			// olive, grey-green and brown): pasture dull olive, winter corn a faint green, plough dark brown, stubble pale
			// buff, wet meadow dark, conifers green-black, bare broadleaf grey-brown with a purple cast
			// (bare broadleaf lifted to a grey-brown with a purple cast, the art director's second look, 20:08Z)
			{ { 100, 100, 82 }, { 68, 74, 63 }, { 98, 104, 82 }, { 84, 70, 58 }, { 138, 128, 104 }, { 116, 108, 88 }, { 104, 110, 80 },
				{ 38, 45, 39 }, { 90, 82, 82 }, { 64, 59, 57 }, { 86, 86, 72 }, { 98, 100, 80 },
				{ 0.30, 0.25, 0.29, 0.05, 0.08, 0.0, 0.03 }, 1.0 },
			// spring (April): fresh grass and corn, brown seedbeds, rape in flower here and there
			{ { 94, 120, 66 }, { 86, 112, 70 }, { 96, 126, 62 }, { 110, 90, 70 }, { 140, 128, 96 }, { 122, 116, 82 }, { 190, 176, 64 },
				{ 42, 56, 42 }, { 96, 104, 70 }, { 64, 78, 48 }, { 84, 104, 60 }, { 92, 118, 64 },
				{ 0.30, 0.32, 0.18, 0.0, 0.08, 0.06, 0.06 }, 0.3 },
			// summer (July): deep green grass, ripening corn, the first stubble
			{ { 86, 114, 58 }, { 80, 106, 62 }, { 170, 152, 92 }, { 118, 98, 76 }, { 176, 162, 116 }, { 128, 122, 82 }, { 186, 166, 100 },
				{ 40, 54, 38 }, { 58, 78, 42 }, { 52, 70, 40 }, { 72, 96, 52 }, { 88, 112, 58 },
				{ 0.30, 0.30, 0.04, 0.12, 0.06, 0.10, 0.08 }, 0.0 },
			// autumn (October): stubble and plough, grass still green, broadleaf turning
			{ { 94, 112, 68 }, { 86, 104, 72 }, { 104, 116, 70 }, { 100, 82, 64 }, { 152, 138, 102 }, { 124, 112, 84 }, { 132, 104, 62 },
				{ 42, 54, 44 }, { 112, 92, 62 }, { 66, 66, 48 }, { 84, 94, 62 }, { 94, 108, 70 },
				{ 0.30, 0.16, 0.32, 0.12, 0.06, 0.0, 0.04 }, 0.2 },
		};

		/** Tropic: the wet tropics (Malaya, the Indies, the Philippines, New Guinea, the islands). Slots: pasture the
		 * clearings' lalang and kunai grass, wet pasture swamp and nipa, cereal upland rice, sugar cane and gardens,
		 * plough fresh-cleared laterite, stubble a cut or burnt clearing, fallow secondary scrub (belukar), bright the
		 * clearings' paddies (pale stubble in the dry months, flooded and water-bright in the wet, gold as they ripen);
		 * conifer the estates (rubber, coconut and oil palm, in rows, darker than the forest round them), broadleaf the
		 * rain forest's canopy, hedge bamboo and shrubs, garden a kampong's fruit trees and bananas, grass the paths'
		 * grass. No winter: the trees keep their leaves. */
		const Paint TropicFour[4] = {
			// December to February (the drier months north of the line; at the line, the year is all one)
			{ { 127, 132, 84 }, { 63, 81, 59 }, { 112, 130, 76 }, { 135, 93, 71 }, { 154, 140, 104 }, { 85, 105, 64 }, { 147, 141, 107 },
				{ 54, 73, 48 }, { 64, 85, 53 }, { 69, 89, 56 }, { 89, 109, 67 }, { 113, 125, 77 },
				{ 0.30, 0.12, 0.08, 0.06, 0.28, 0.10, 0.06 }, 0.0 },
			// March to May: the hot weather, the lalang palest
			{ { 134, 134, 88 }, { 65, 82, 59 }, { 114, 129, 78 }, { 139, 95, 71 }, { 157, 142, 106 }, { 88, 105, 66 }, { 153, 144, 109 },
				{ 54, 73, 48 }, { 65, 85, 53 }, { 71, 89, 56 }, { 91, 109, 67 }, { 118, 127, 79 },
				{ 0.30, 0.10, 0.12, 0.06, 0.28, 0.08, 0.06 }, 0.0 },
			// June to August: the rains; the paddies flooded
			{ { 107, 128, 72 }, { 60, 81, 59 }, { 103, 135, 73 }, { 130, 91, 70 }, { 147, 139, 103 }, { 82, 106, 63 }, { 127, 139, 136 },
				{ 52, 73, 47 }, { 60, 84, 51 }, { 66, 90, 54 }, { 84, 110, 65 }, { 103, 126, 72 },
				{ 0.28, 0.18, 0.06, 0.0, 0.28, 0.14, 0.06 }, 0.0 },
			// September to November: the late rains; the paddies ripening
			{ { 110, 128, 74 }, { 62, 81, 59 }, { 124, 135, 78 }, { 134, 93, 71 }, { 150, 140, 104 }, { 84, 106, 64 }, { 156, 149, 96 },
				{ 52, 73, 47 }, { 62, 85, 53 }, { 68, 90, 56 }, { 86, 110, 67 }, { 107, 126, 74 },
				{ 0.28, 0.16, 0.06, 0.04, 0.28, 0.12, 0.06 }, 0.0 },
		};

		/** RiceSouth: monsoon rice country with no winter (the Irrawaddy and its delta, the plain of Siam, Tonkin and the
		 * Mekong, Bengal, Java, south China). One crop with the south-west monsoon: ploughed and flooded in June and July,
		 * green through the rains, gold and cut in November and December, the paddies dry and cracked in the hot weather.
		 * Slots: pasture the village grazing, wet pasture swamp, cereal the growing rice (green), plough the paddy without
		 * a crop (bare earth when dry, standing water in the rains), stubble the cut paddies, fallow dry fallow, bright
		 * the ripe rice; conifer the sugar, toddy and coconut palms, broadleaf the village groves and the monsoon forest
		 * (some of it leafless in the hot weather), hedge the bamboo, grass the bunds. */
		const Paint RiceSouthFour[4] = {
			// December to February: the cool dry weather after the harvest: straw stubble, the last fields cut
			{ { 130, 128, 82 }, { 78, 96, 62 }, { 112, 128, 64 }, { 130, 112, 88 }, { 170, 150, 102 }, { 150, 134, 96 }, { 180, 160, 90 },
				{ 60, 86, 46 }, { 66, 90, 48 }, { 82, 104, 56 }, { 86, 108, 58 }, { 142, 134, 92 },
				{ 0.06, 0.08, 0.06, 0.50, 0.22, 0.04, 0.04 }, 0.0 },
			// March to May: the hot weather: bare, cracked paddies and dust
			{ { 150, 138, 92 }, { 84, 98, 64 }, { 118, 128, 66 }, { 156, 128, 94 }, { 176, 156, 108 }, { 164, 142, 100 }, { 180, 160, 92 },
				{ 62, 84, 46 }, { 96, 98, 60 }, { 90, 104, 58 }, { 92, 106, 60 }, { 156, 142, 96 },
				{ 0.06, 0.04, 0.30, 0.30, 0.26, 0.0, 0.04 }, 0.2 },
			// June to August: the monsoon: the paddies flooded for transplanting, water-bright, the seedbeds bright green
			{ { 100, 128, 58 }, { 66, 96, 62 }, { 104, 146, 64 }, { 126, 140, 140 }, { 150, 140, 98 }, { 94, 118, 58 }, { 170, 156, 86 },
				{ 58, 86, 44 }, { 58, 88, 44 }, { 66, 96, 48 }, { 78, 108, 52 }, { 104, 128, 62 },
				{ 0.06, 0.30, 0.50, 0.0, 0.06, 0.0, 0.08 }, 0.0 },
			// September to November: the rice green and then gold
			{ { 104, 128, 60 }, { 68, 96, 62 }, { 94, 136, 56 }, { 128, 140, 136 }, { 166, 148, 100 }, { 100, 118, 60 }, { 178, 160, 86 },
				{ 58, 86, 44 }, { 60, 88, 46 }, { 68, 96, 48 }, { 80, 108, 54 }, { 112, 128, 66 },
				{ 0.06, 0.46, 0.08, 0.06, 0.06, 0.24, 0.04 }, 0.0 },
		};

		/** RiceNorth: rice country with a winter (Japan south of Hokkaido, Korea, the Yangtze, Szechwan). The paddies
		 * drained after the October harvest, wheat, barley and rape on the dry fields and on drained paddies over the
		 * winter; flooded and transplanted in May and June; deep green in summer; gold in October. Slots: pasture the
		 * hillsides' grass, cereal the green crop (winter wheat, then the rice), plough the paddy without a crop (dark
		 * earth drained, water-bright flooded), stubble the cut rice, bright the rape in flower in spring and the ripe rice
		 * in autumn; conifer cedar, cypress and pine on the hills, broadleaf oak, maple and camphor (bare in part in
		 * winter, red and yellow in autumn), hedge tea hedges and bamboo, grass the bunds. */
		const Paint RiceNorthFour[4] = {
			// December to February: drained paddies and their stubble, winter wheat a faint green
			{ { 128, 120, 90 }, { 90, 90, 72 }, { 104, 116, 72 }, { 100, 86, 70 }, { 140, 128, 100 }, { 120, 110, 86 }, { 112, 118, 78 },
				{ 40, 54, 42 }, { 92, 86, 78 }, { 62, 76, 54 }, { 90, 98, 70 }, { 134, 124, 94 },
				{ 0.04, 0.20, 0.20, 0.42, 0.08, 0.0, 0.06 }, 0.7 },
			// March to May (April): green wheat, the rape in flower, the paddies flooding for the transplanting
			{ { 98, 120, 66 }, { 84, 100, 70 }, { 100, 128, 62 }, { 124, 136, 138 }, { 142, 130, 100 }, { 112, 112, 80 }, { 190, 176, 72 },
				{ 44, 60, 44 }, { 100, 120, 70 }, { 66, 88, 54 }, { 90, 112, 62 }, { 100, 122, 64 },
				{ 0.04, 0.30, 0.40, 0.04, 0.06, 0.10, 0.06 }, 0.2 },
			// June to August: the rice deep green, the last paddies still standing in water in June, the wheat cut
			{ { 84, 116, 56 }, { 76, 100, 62 }, { 82, 124, 50 }, { 116, 134, 130 }, { 170, 154, 104 }, { 96, 116, 62 }, { 120, 150, 66 },
				{ 38, 56, 40 }, { 56, 82, 42 }, { 54, 78, 44 }, { 76, 104, 52 }, { 84, 114, 56 },
				{ 0.04, 0.58, 0.16, 0.04, 0.04, 0.08, 0.06 }, 0.0 },
			// September to November (October): the rice gold and cut, the maples turning
			{ { 110, 116, 70 }, { 86, 96, 68 }, { 110, 128, 62 }, { 102, 88, 70 }, { 156, 140, 100 }, { 120, 114, 82 }, { 176, 156, 84 },
				{ 40, 56, 42 }, { 128, 96, 60 }, { 66, 80, 52 }, { 90, 104, 62 }, { 124, 124, 82 },
				{ 0.04, 0.12, 0.06, 0.30, 0.06, 0.38, 0.04 }, 0.2 },
		};

		/** NorthChina: the loess and the North China plain, and Manchuria's: a cold dry winter and a short wet summer.
		 * Slots: cereal winter wheat then kaoliang and millet, plough the tilled loess (buff), stubble the cut fields,
		 * bright maize in summer and the ripe kaoliang (red-brown) in autumn; conifer the pines of graves and temples,
		 * broadleaf poplar, willow and jujube (bare in winter), hedge the tree lines, grass the field edges. */
		const Paint NorthChinaFour[4] = {
			// December to February: bare buff loess, stubble, winter wheat a trace of green, trees bare
			{ { 160, 144, 108 }, { 128, 120, 96 }, { 134, 136, 96 }, { 158, 134, 100 }, { 176, 158, 120 }, { 166, 148, 112 }, { 148, 140, 104 },
				{ 54, 66, 54 }, { 114, 104, 92 }, { 104, 96, 84 }, { 132, 124, 98 }, { 162, 146, 110 },
				{ 0.03, 0.32, 0.30, 0.25, 0.08, 0.0, 0.02 }, 1.0 },
			// March to May: green wheat on the tilled loess, willows and poplars in new leaf
			{ { 140, 140, 90 }, { 112, 120, 84 }, { 112, 134, 68 }, { 172, 150, 110 }, { 176, 158, 118 }, { 160, 146, 108 }, { 150, 146, 98 },
				{ 56, 70, 54 }, { 114, 132, 76 }, { 100, 116, 70 }, { 110, 126, 72 }, { 136, 138, 88 },
				{ 0.03, 0.42, 0.38, 0.0, 0.10, 0.0, 0.07 }, 0.3 },
			// June to August: kaoliang and millet tall and green, maize, the wheat's stubble
			{ { 96, 120, 60 }, { 84, 108, 62 }, { 82, 112, 52 }, { 166, 144, 104 }, { 184, 166, 116 }, { 120, 126, 74 }, { 104, 132, 58 },
				{ 50, 66, 48 }, { 64, 88, 46 }, { 62, 86, 46 }, { 84, 110, 54 }, { 100, 122, 62 },
				{ 0.03, 0.48, 0.06, 0.14, 0.06, 0.13, 0.10 }, 0.0 },
			// September to November: the kaoliang ripe and red-brown, the harvest, the loess tilled again
			{ { 144, 136, 92 }, { 116, 116, 84 }, { 150, 140, 84 }, { 162, 138, 102 }, { 178, 160, 116 }, { 150, 138, 98 }, { 148, 94, 66 },
				{ 54, 68, 52 }, { 150, 136, 78 }, { 112, 106, 76 }, { 128, 124, 86 }, { 152, 140, 98 },
				{ 0.03, 0.14, 0.26, 0.28, 0.07, 0.20, 0.02 }, 0.3 },
		};

		/** DryPlain: the plains of India and the Indus: the cool weather's wheat (rabi) and mustard, the hot weather's
		 * dust, the monsoon's millet, maize and rice (kharif). Slots: cereal the green crop, plough the bare field (dust,
		 * or flooded rice in the rains), stubble the cut fields, bright the mustard in flower in the cool weather and the
		 * young rice in the rains; conifer the mango groves and neem (dark, evergreen), broadleaf babul and other thorn
		 * trees (dull olive), hedge the thorn and cactus hedges, grass the field edges. */
		const Paint DryPlainFour[4] = {
			// December to February: the cool weather: green wheat on the watered fields, mustard yellow, the rest fallow
			{ { 148, 138, 92 }, { 100, 108, 74 }, { 108, 128, 64 }, { 164, 140, 104 }, { 176, 156, 112 }, { 170, 150, 108 }, { 196, 176, 70 },
				{ 64, 82, 48 }, { 98, 102, 66 }, { 104, 104, 70 }, { 98, 112, 64 }, { 156, 142, 100 },
				{ 0.06, 0.34, 0.14, 0.14, 0.22, 0.06, 0.04 }, 0.0 },
			// March to May: the hot weather: the wheat ripe and cut, stubble and dust
			{ { 178, 156, 108 }, { 120, 116, 82 }, { 186, 164, 104 }, { 174, 146, 108 }, { 186, 166, 118 }, { 182, 156, 112 }, { 190, 168, 124 },
				{ 64, 80, 48 }, { 112, 108, 72 }, { 120, 112, 78 }, { 110, 114, 70 }, { 180, 160, 112 },
				{ 0.06, 0.16, 0.20, 0.30, 0.24, 0.0, 0.04 }, 0.15 },
			// June to August: the monsoon: millet and maize green, the rice fields flooded
			{ { 106, 128, 60 }, { 76, 104, 62 }, { 96, 130, 56 }, { 122, 134, 126 }, { 160, 146, 104 }, { 112, 128, 66 }, { 116, 148, 64 },
				{ 58, 82, 44 }, { 70, 96, 48 }, { 80, 104, 54 }, { 84, 114, 56 }, { 104, 128, 62 },
				{ 0.08, 0.40, 0.12, 0.0, 0.24, 0.10, 0.06 }, 0.0 },
			// September to November: the monsoon's crops ripe and cut, the rice gold, the cool weather's sown
			{ { 136, 134, 82 }, { 92, 104, 70 }, { 154, 144, 86 }, { 156, 134, 100 }, { 170, 152, 108 }, { 140, 134, 88 }, { 172, 156, 86 },
				{ 60, 82, 46 }, { 82, 98, 54 }, { 96, 104, 62 }, { 96, 112, 62 }, { 140, 136, 88 },
				{ 0.06, 0.26, 0.24, 0.20, 0.14, 0.06, 0.04 }, 0.0 },
		};

		/** Savanna: the dry tropics (northern Australia's Top End, and the table's savanna elsewhere): no fields to speak
		 * of, but the bush in patches. Slots: pasture the spear grass and other tall grass (green in the wet, cured to
		 * straw in the dry), wet pasture the flood plains, cereal the greener grass by the creeks, plough bare red earth,
		 * stubble the palest dry grass, fallow scrub, bright burnt ground late in the dry and the fresh flush in the wet;
		 * conifer pandanus and cypress pine, broadleaf the eucalypts (olive and grey-green, never bare), hedge scrub,
		 * garden a homestead's trees. (Rows as the north has them: for the Top End the wet is December to March, the
		 * northern June to August, by the turn of the south.) */
		const Paint SavannaFour[4] = {
			// the dry season (the north's December to February): cured grass, red earth
			{ { 165, 150, 111 }, { 121, 123, 93 }, { 129, 130, 91 }, { 143, 98, 74 }, { 177, 164, 125 }, { 118, 115, 84 }, { 70, 62, 55 },
				{ 71, 80, 59 }, { 100, 105, 78 }, { 109, 107, 80 }, { 117, 120, 87 }, { 167, 154, 116 },
				{ 0.40, 0.06, 0.08, 0.20, 0.14, 0.08, 0.04 }, 0.0 },
			// the late dry (the north's March to May): the palest grass, the most fire scars
			{ { 177, 160, 121 }, { 128, 125, 95 }, { 140, 135, 96 }, { 148, 100, 74 }, { 185, 170, 131 }, { 125, 119, 88 }, { 64, 58, 52 },
				{ 71, 80, 59 }, { 103, 105, 79 }, { 112, 109, 82 }, { 119, 121, 89 }, { 179, 164, 125 },
				{ 0.36, 0.04, 0.10, 0.20, 0.14, 0.14, 0.02 }, 0.0 },
			// the wet (the north's June to August): tall green grass, the flood plains under water
			{ { 106, 124, 72 }, { 113, 128, 119 }, { 99, 122, 69 }, { 126, 87, 68 }, { 129, 132, 90 }, { 90, 107, 66 }, { 113, 136, 76 },
				{ 63, 78, 54 }, { 82, 97, 64 }, { 90, 103, 67 }, { 99, 117, 73 }, { 108, 124, 73 },
				{ 0.50, 0.08, 0.12, 0.06, 0.04, 0.12, 0.08 }, 0.0 },
			// the early dry (the north's September to November): the grass yellowing
			{ { 147, 143, 99 }, { 113, 122, 97 }, { 118, 126, 81 }, { 137, 94, 71 }, { 162, 153, 114 }, { 104, 110, 74 }, { 120, 129, 83 },
				{ 66, 78, 55 }, { 91, 100, 70 }, { 100, 104, 74 }, { 109, 118, 80 }, { 149, 143, 103 },
				{ 0.46, 0.08, 0.10, 0.10, 0.14, 0.08, 0.04 }, 0.0 },
		};
	}

	const char* NameOf(Climate C)
	{
		switch (C)
		{
		case Climate::North: return "northern farmland";
		case Climate::Tropic: return "the wet tropics";
		case Climate::RiceSouth: return "rice country without a winter";
		case Climate::RiceNorth: return "rice country with a winter";
		case Climate::NorthChina: return "the loess and the North China plain";
		case Climate::DryPlain: return "the dry plains of India";
		case Climate::Savanna: return "the dry tropics";
		default: return "";
		}
	}

	Climate ClimateOf(double Latitude, double Longitude)
	{
		if (!std::isfinite(Latitude) || !std::isfinite(Longitude))
		{
			return Climate::North;
		}
		double Lon = Longitude;
		while (Lon > 180.0) Lon -= 360.0;
		while (Lon < -180.0) Lon += 360.0;
		const double Lat = Latitude;
		const char* C = WorldClimate::At(Lat, Lon);
		// (monsoon Asia: India to Japan; the table's monsoon elsewhere, the Caribbean's, Brazil's and Natal's, is wet tropics)
		const bool bAsia = Lon >= 60.0 && Lon <= 150.0;
		// (the table's jungle over Burma, Siam and Indochina lies over its own boxes of their rice plains, the Irrawaddy's,
		// the plain of Siam's, Tonkin's and the Mekong's: seen from 7 km those plains are paddies, so a raid there is on
		// rice country; the land battle keeps its jungle look on them, LandScape's CountryOf)
		if (Is(C, "jungle")) return bAsia && WorldClimate::Within(Lat, Lon, "monsoon") ? Climate::RiceSouth : Climate::Tropic;
		if (Is(C, "monsoon"))
		{
			if (!bAsia) return Climate::Tropic;
			return Lat >= 26.0 ? Climate::RiceNorth : Climate::RiceSouth;
		}
		// (the North China plain is the table's dry plain east of 100 degrees; India's and the Indus's west of it)
		if (Is(C, "dryplain")) return Lon >= 100.0 ? Climate::NorthChina : Climate::DryPlain;
		// (Manchuria's prairie, as LandScape's CountryOf takes it for the dry plains)
		if (Is(C, "prairie") && Lon > 118.0 && Lon < 132.0 && Lat > 40.0 && Lat < 50.0) return Climate::NorthChina;
		// (Korea's rice, as LandScape's CountryOf takes it for rice country)
		if (Is(C, "temperate") && Lon > 124.0 && Lon < 131.5 && Lat > 33.0 && Lat < 42.0) return Climate::RiceNorth;
		if (Is(C, "savanna")) return Climate::Savanna;
		// (the dry margin of Australia round its desert)
		if (Is(C, "steppe") && Lat < 0.0 && Lon > 110.0 && Lon < 155.0) return Climate::Savanna;
		return Climate::North;
	}

	int SeasonMonthOf(double Latitude, int Month)
	{
		const int M = std::clamp(Month, 1, 12);
		return std::isfinite(Latitude) && Latitude < 0.0 ? (M + 5) % 12 + 1 : M;
	}

	const Paint* FourOf(Climate C)
	{
		switch (C)
		{
		case Climate::Tropic: return TropicFour;
		case Climate::RiceSouth: return RiceSouthFour;
		case Climate::RiceNorth: return RiceNorthFour;
		case Climate::NorthChina: return NorthChinaFour;
		case Climate::DryPlain: return DryPlainFour;
		case Climate::Savanna: return SavannaFour;
		default: return NorthFour;
		}
	}

	Lay LayOf(Climate C)
	{
		Lay L; // (North's: AirLand's own)
		switch (C)
		{
		case Climate::Tropic:
			// No hedges: the clearings' edges are tracks and drains; rain forest round them; rubber and coconut estates;
			// kampongs, a mission church in a few; attap roofs; red laterite tracks; a coral shore and a clear sea.
			L.Hedges = 0.0; L.Lengths = 0.8; L.Blocks = 0.8; L.Forest = 3.0; L.Plant = 3.0; L.Villages = 0.6; L.Churches = 0.2;
			L.FarmTile = 0.15; L.Tile = { 138, 84, 62 }; L.Thatch = { 122, 110, 84 };
			L.Roofs[0] = { 120, 108, 82 }; L.Roofs[1] = { 110, 100, 78 }; L.Roofs[2] = { 140, 136, 128 };
			L.Track = { 164, 102, 66 }; L.Ride = { 150, 98, 66 }; L.Ditch = { 58, 78, 58 }; L.MeadowDitch = { 52, 74, 62 }; L.MeadowWater = { 112, 128, 124 };
			L.Yard = { 150, 112, 82 }; L.Lane = { 160, 104, 70 }; L.River = { 84, 80, 60 };
			L.SeaDeep = { 24, 76, 100 }; L.SeaShallow = { 64, 138, 136 }; L.Flats = { 196, 186, 154 }; L.Shore = { 184, 172, 136 };
			L.SeaSheet = { 26, 76, 98 }; L.LandSheet = { 70, 96, 52 };
			break;
		case Climate::RiceSouth:
			// Paddies 15 to 50 m across, 30 to 120 m long, in blocks between the canals; palm groves; no hedges and no
			// churches; thatch and a few tile roofs; pale dusty tracks; brown rivers; a silty delta's sea.
			L.Hedges = 0.0; L.Strips = 0.35; L.Lengths = 0.18; L.Blocks = 0.7; L.Forest = 0.5; L.Churches = 0.0;
			L.FarmTile = 0.1; L.Tile = { 124, 90, 72 }; L.Thatch = { 138, 120, 86 };
			L.Roofs[0] = { 136, 118, 86 }; L.Roofs[1] = { 124, 110, 82 }; L.Roofs[2] = { 104, 96, 84 };
			L.Track = { 164, 148, 114 }; L.Ride = { 150, 132, 100 }; L.Ditch = { 74, 92, 74 }; L.MeadowDitch = { 60, 80, 72 }; L.MeadowWater = { 118, 132, 132 };
			L.Yard = { 152, 136, 104 }; L.Lane = { 160, 144, 112 }; L.River = { 96, 88, 66 };
			L.SeaDeep = { 40, 74, 82 }; L.SeaShallow = { 100, 110, 90 }; L.Flats = { 150, 138, 108 }; L.Shore = { 160, 148, 114 };
			L.SeaSheet = { 40, 72, 80 }; L.LandSheet = { 104, 118, 66 };
			break;
		case Climate::RiceNorth:
			// Paddies 16 to 56 m across, 40 to 160 m long; wooded hills, cedar plantations; grey tile roofs; no hedges and
			// no churches; grey-brown tracks; grey sand.
			L.Hedges = 0.0; L.Strips = 0.4; L.Lengths = 0.25; L.Blocks = 0.75; L.Forest = 1.6; L.Plant = 1.5; L.Villages = 1.1; L.Churches = 0.0;
			L.FarmTile = 0.55; L.Tile = { 96, 98, 102 }; L.Thatch = { 128, 112, 86 };
			L.Roofs[0] = { 92, 94, 98 }; L.Roofs[1] = { 108, 108, 110 }; L.Roofs[2] = { 124, 110, 88 };
			L.Track = { 148, 138, 116 }; L.Ride = { 122, 114, 96 }; L.Ditch = { 70, 82, 72 }; L.MeadowDitch = { 60, 76, 70 }; L.MeadowWater = { 118, 130, 134 };
			L.Yard = { 138, 130, 112 }; L.Lane = { 146, 136, 116 }; L.River = { 82, 84, 72 };
			L.SeaDeep = { 32, 60, 80 }; L.SeaShallow = { 64, 96, 98 }; L.Flats = { 140, 134, 116 }; L.Shore = { 146, 138, 116 };
			L.SeaSheet = { 32, 60, 80 }; L.LandSheet = { 86, 104, 62 };
			break;
		case Climate::NorthChina:
			// Long narrow strips, almost no woods, no hedges and no churches; grey tile and mud roofs; pale loess roads
			// and gullies; the Yellow River's water; the Gulf of Chihli's silty sea.
			L.Hedges = 0.0; L.Strips = 0.6; L.Forest = 0.15; L.Plant = 0.3; L.Churches = 0.0;
			L.FarmTile = 0.4; L.Tile = { 104, 102, 100 }; L.Thatch = { 152, 136, 104 };
			L.Roofs[0] = { 108, 106, 104 }; L.Roofs[1] = { 150, 134, 104 }; L.Roofs[2] = { 126, 116, 98 };
			L.Track = { 186, 166, 126 }; L.Ride = { 170, 152, 116 }; L.Ditch = { 124, 112, 88 }; L.MeadowDitch = { 96, 104, 88 }; L.MeadowWater = { 122, 128, 122 };
			L.Yard = { 176, 158, 120 }; L.Lane = { 184, 164, 124 }; L.River = { 128, 110, 80 };
			L.SeaDeep = { 56, 74, 76 }; L.SeaShallow = { 114, 114, 94 }; L.Flats = { 164, 150, 116 }; L.Shore = { 174, 160, 124 };
			L.SeaSheet = { 54, 74, 76 }; L.LandSheet = { 150, 138, 102 };
			break;
		case Climate::DryPlain:
			// Small fields, few woods but mango groves, no hedges and no churches; country tile and mud roofs; dusty
			// tracks and canals.
			L.Hedges = 0.0; L.Strips = 0.5; L.Lengths = 0.4; L.Blocks = 0.8; L.Forest = 0.3; L.Plant = 0.6; L.Churches = 0.0;
			L.FarmTile = 0.35; L.Tile = { 140, 90, 70 }; L.Thatch = { 150, 132, 100 };
			L.Roofs[0] = { 148, 130, 100 }; L.Roofs[1] = { 138, 96, 74 }; L.Roofs[2] = { 160, 146, 116 };
			L.Track = { 178, 154, 116 }; L.Ride = { 164, 140, 104 }; L.Ditch = { 98, 106, 84 }; L.MeadowDitch = { 84, 98, 84 }; L.MeadowWater = { 122, 132, 128 };
			L.Yard = { 176, 156, 118 }; L.Lane = { 176, 152, 114 }; L.River = { 100, 94, 74 };
			L.SeaDeep = { 36, 72, 92 }; L.SeaShallow = { 86, 118, 110 }; L.Flats = { 186, 172, 136 }; L.Shore = { 180, 166, 130 };
			L.SeaSheet = { 36, 72, 90 }; L.LandSheet = { 150, 138, 96 };
			break;
		case Climate::Savanna:
			// The bush in wide patches, open woodland, no plantations, few homesteads, iron roofs, red laterite tracks; a
			// clear tropic sea over the shelf.
			L.Hedges = 0.0; L.Strips = 3.0; L.Lengths = 2.5; L.Blocks = 2.0; L.Forest = 2.5; L.Plant = 0.0; L.Villages = 0.25; L.Churches = 0.3;
			L.FarmTile = 0.7; L.Tile = { 150, 150, 146 }; L.Thatch = { 138, 110, 86 };
			L.Roofs[0] = { 150, 150, 146 }; L.Roofs[1] = { 138, 112, 88 }; L.Roofs[2] = { 124, 124, 120 };
			L.Track = { 166, 98, 62 }; L.Ride = { 156, 96, 62 }; L.Ditch = { 96, 98, 66 }; L.MeadowDitch = { 82, 96, 72 }; L.MeadowWater = { 116, 130, 122 };
			L.Yard = { 164, 108, 72 }; L.Lane = { 166, 100, 64 }; L.River = { 86, 84, 64 };
			L.SeaDeep = { 28, 82, 102 }; L.SeaShallow = { 76, 136, 132 }; L.Flats = { 172, 150, 116 }; L.Shore = { 192, 176, 138 };
			L.SeaSheet = { 28, 82, 100 }; L.LandSheet = { 150, 124, 82 };
			break;
		default:
			break;
		}
		return L;
	}

	Season Blend(const Paint* Four, int Month)
	{
		// (months 1..12 by the weather's seasons: winter December to February, spring March to May and so on, each held
		// most of its three months and turning to the next in its last; AirLand's SeasonOf of before, step for step)
		const double At = std::fmod(static_cast<double>(std::clamp(Month, 1, 12) % 12) / 3.0, 4.0);
		const int A = static_cast<int>(std::floor(At)) % 4, B = (A + 1) % 4;
		const double T = SmoothStep(0.45, 1.0, At - std::floor(At)); // hold each season most of its three months
		const Paint& X = Four[A];
		const Paint& N = Four[B];
		Season S;
		S.Pasture = Over(Of(X.Pasture), Of(N.Pasture), T);
		S.WetPasture = Over(Of(X.WetPasture), Of(N.WetPasture), T);
		S.Cereal = Over(Of(X.Cereal), Of(N.Cereal), T);
		S.Plough = Over(Of(X.Plough), Of(N.Plough), T);
		S.Stubble = Over(Of(X.Stubble), Of(N.Stubble), T);
		S.Fallow = Over(Of(X.Fallow), Of(N.Fallow), T);
		S.Bright = Over(Of(X.Bright), Of(N.Bright), T);
		S.Conifer = Over(Of(X.Conifer), Of(N.Conifer), T);
		S.Broadleaf = Over(Of(X.Broadleaf), Of(N.Broadleaf), T);
		S.Hedge = Over(Of(X.Hedge), Of(N.Hedge), T);
		S.Garden = Over(Of(X.Garden), Of(N.Garden), T);
		S.Grass = Over(Of(X.Grass), Of(N.Grass), T);
		for (int K = 0; K < 7; ++K)
		{
			S.Share[K] = Lerp(X.Share[K], N.Share[K], T);
		}
		S.Bare = Lerp(X.Bare, N.Bare, T);
		return S;
	}

	Ground Choose(double Latitude, double Longitude, int Month)
	{
		Ground G;
		G.bKnown = std::isfinite(Latitude) && std::isfinite(Longitude);
		G.C = ClimateOf(Latitude, Longitude);
		G.Month = std::clamp(Month, 1, 12);
		// (the south's season only where the place is known: a place not known is painted as before)
		G.bSouth = G.bKnown && Latitude < 0.0;
		G.SeasonMonth = G.bKnown ? SeasonMonthOf(Latitude, Month) : G.Month;
		G.S = Blend(FourOf(G.C), G.SeasonMonth);
		G.L = LayOf(G.C);
		return G;
	}

	std::string Line(const Ground& G)
	{
		static const char* const Months[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
		std::string Out = NameOf(G.C);
		Out += ", ";
		Out += Months[std::clamp(G.Month, 1, 12) - 1];
		if (G.SeasonMonth != G.Month)
		{
			Out += " (south of the equator: painted as ";
			Out += Months[std::clamp(G.SeasonMonth, 1, 12) - 1];
			Out += ")";
		}
		return Out;
	}
}
