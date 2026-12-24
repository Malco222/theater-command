// The ground's climate under a raid with no stage (Source/TheaterCommand/Battle/AirLandClimate, read by Battle/AirLand;
// the Pacific mends of 15 December 2026: a raid on Chungking, Manila, Rangoon, Singapore or Darwin flew over the north
// German plain, Darwin in December under its grey winter, and a target Japan held had no ground at all).
//
//   A. Europe unchanged: for every European target here (and a place not known), every month, the choice is northern
//      farmland, its season the month itself, and its paint the north German plain's of before value for value, to the
//      bit: the season as AirLand's SeasonOf mixed it before the climates (its table and its mixing copied here from
//      b519bae2 as they stood), and every steady paint and scale of the lie AirLand's own literal of before.
//   B. The far side's climates: each Asian and Pacific target in the country the climate table puts it in; the tropics
//      and the dry tropics never in winter (no bare trees), without hedges, on red laterite tracks; rice country's
//      paddies water-bright in the months they stand flooded; the south's season the opposite one (Darwin in December
//      in the wet, Sydney in July in its winter); every season's shares a whole.
//   C. (--paint <recording> <towns.json> [expected]) The painter itself over Bremen's board: the painted ground's
//      hash in a sample of rows of each of its three pictures, and its tally, given Bremen's place on the earth and
//      given none, for the recording's month and the four a season turns in and four terrains. Every line must be the expected file's,
//      to the byte: data/paint-europe-b519bae2.txt, made by this very program built against b519bae2's own Battle files
//      (AIR_GROUND_BASE, which knows no place on the earth: run.sh says how). That painter's pictures were sharp to
//      their edges, so these are painted without the rims they have had since 54767a26 (AIR-SCENE.md item 127). Then,
//      with their rims as the game paints them, the same board in December, and as Singapore, Darwin and Chungking,
//      which must differ from it: every line the second file's, to the byte: data/paint-rims-54767a26.txt, that
//      commit's painter's, before it kept what neighbouring points share (item 131).
//   D. (with C) The painted ground is the same bytes however its rows are shared out: whole, by 32 and by 2 rows
//      (Battle/AirBands.h), its shadows by 64 and by 32.
//
//     Tools/air_ground/run.sh [out folder]
//     air_ground_test                                     (A and B)
//     air_ground_test --paint <recording.json> <towns.json> [expected.txt [expected rims.txt]]   (C and D)

#ifndef AIR_GROUND_BASE
#include "Battle/AirLandClimate.h"
#endif
#ifdef AIR_GROUND_PAINT
#include "Battle/AirFeed.h"
#include "Battle/AirLand.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Fails = 0;
	void Check(bool bOk, const std::string& What)
	{
		std::printf("  %s %s\n", bOk ? "ok  " : "FAIL", What.c_str());
		if (!bOk)
		{
			++Fails;
		}
	}
	const double NaN = std::numeric_limits<double>::quiet_NaN();

	struct Target
	{
		const char* Name;
		double Lat, Lon;
	};

#ifndef AIR_GROUND_BASE
	// ---- b519bae2's AirLand SeasonOf, as it stood (Battle/AirLand.cpp, lines 86 to 175): its ink, its table, its mixing ----
	namespace Old
	{
		inline double Clamp01(double V) { return V < 0.0 ? 0.0 : (V > 1.0 ? 1.0 : V); }
		inline double Lerp(double A, double B, double T) { return A + (B - A) * T; }
		inline double SmoothStep(double A, double B, double V)
		{
			const double T = Clamp01((V - A) / (B - A));
			return T * T * (3.0 - 2.0 * T);
		}
		struct Ink
		{
			float R = 0.0f, G = 0.0f, B = 0.0f, H = 0.0f;
		};
		inline Ink Rgb(int R, int G, int B, double H = 0.0) { return Ink{ static_cast<float>(R), static_cast<float>(G), static_cast<float>(B), static_cast<float>(H) }; }
		inline Ink Over(const Ink& A, const Ink& B, double T)
		{
			const float F = static_cast<float>(Clamp01(T));
			return Ink{ A.R + (B.R - A.R) * F, A.G + (B.G - A.G) * F, A.B + (B.B - A.B) * F, A.H + (B.H - A.H) * F };
		}
		struct Season
		{
			Ink Pasture, WetPasture, Cereal, Plough, Stubble, Fallow, Bright;
			Ink Conifer, Broadleaf, Hedge, Garden, Grass;
			double Share[7];
			double Bare;
		};
		Season SeasonOf(int Month)
		{
			static const Season Four[4] = {
				{ Rgb(100, 100, 82), Rgb(68, 74, 63), Rgb(98, 104, 82), Rgb(84, 70, 58), Rgb(138, 128, 104), Rgb(116, 108, 88), Rgb(104, 110, 80),
					Rgb(38, 45, 39), Rgb(90, 82, 82), Rgb(64, 59, 57), Rgb(86, 86, 72), Rgb(98, 100, 80),
					{ 0.30, 0.25, 0.29, 0.05, 0.08, 0.0, 0.03 }, 1.0 },
				{ Rgb(94, 120, 66), Rgb(86, 112, 70), Rgb(96, 126, 62), Rgb(110, 90, 70), Rgb(140, 128, 96), Rgb(122, 116, 82), Rgb(190, 176, 64),
					Rgb(42, 56, 42), Rgb(96, 104, 70), Rgb(64, 78, 48), Rgb(84, 104, 60), Rgb(92, 118, 64),
					{ 0.30, 0.32, 0.18, 0.0, 0.08, 0.06, 0.06 }, 0.3 },
				{ Rgb(86, 114, 58), Rgb(80, 106, 62), Rgb(170, 152, 92), Rgb(118, 98, 76), Rgb(176, 162, 116), Rgb(128, 122, 82), Rgb(186, 166, 100),
					Rgb(40, 54, 38), Rgb(58, 78, 42), Rgb(52, 70, 40), Rgb(72, 96, 52), Rgb(88, 112, 58),
					{ 0.30, 0.30, 0.04, 0.12, 0.06, 0.10, 0.08 }, 0.0 },
				{ Rgb(94, 112, 68), Rgb(86, 104, 72), Rgb(104, 116, 70), Rgb(100, 82, 64), Rgb(152, 138, 102), Rgb(124, 112, 84), Rgb(132, 104, 62),
					Rgb(42, 54, 44), Rgb(112, 92, 62), Rgb(66, 66, 48), Rgb(84, 94, 62), Rgb(94, 108, 70),
					{ 0.30, 0.16, 0.32, 0.12, 0.06, 0.0, 0.04 }, 0.2 },
			};
			const double At = std::fmod(static_cast<double>(std::clamp(Month, 1, 12) % 12) / 3.0, 4.0);
			const int A = static_cast<int>(std::floor(At)) % 4, B = (A + 1) % 4;
			const double T = SmoothStep(0.45, 1.0, At - std::floor(At));
			Season S = Four[A];
			const Season& N = Four[B];
			auto Mx = [T](Ink& X, const Ink& Y) { X = Over(X, Y, T); };
			Mx(S.Pasture, N.Pasture);
			Mx(S.WetPasture, N.WetPasture);
			Mx(S.Cereal, N.Cereal);
			Mx(S.Plough, N.Plough);
			Mx(S.Stubble, N.Stubble);
			Mx(S.Fallow, N.Fallow);
			Mx(S.Bright, N.Bright);
			Mx(S.Conifer, N.Conifer);
			Mx(S.Broadleaf, N.Broadleaf);
			Mx(S.Hedge, N.Hedge);
			Mx(S.Garden, N.Garden);
			Mx(S.Grass, N.Grass);
			for (int K = 0; K < 7; ++K)
			{
				S.Share[K] = Lerp(S.Share[K], N.Share[K], T);
			}
			S.Bare = Lerp(S.Bare, N.Bare, T);
			return S;
		}
	}

	bool Same(float A, float B) { return std::memcmp(&A, &B, sizeof(float)) == 0; }
	bool Same(double A, double B) { return std::memcmp(&A, &B, sizeof(double)) == 0; }
	bool Same(const Old::Ink& A, const AirLandClimate::Tone& B) { return Same(A.R, B.R) && Same(A.G, B.G) && Same(A.B, B.B) && Same(A.H, B.H); }
	bool Same(const AirLandClimate::Colour& C, int R, int G, int B) { return C.R == R && C.G == G && C.B == B; }

	bool SameBits(const AirLandClimate::Season& A, const AirLandClimate::Season& B)
	{
		return std::memcmp(&A, &B, sizeof(AirLandClimate::Season)) == 0;
	}

	bool SameSeason(const Old::Season& O, const AirLandClimate::Season& N)
	{
		bool bOk = Same(O.Pasture, N.Pasture) && Same(O.WetPasture, N.WetPasture) && Same(O.Cereal, N.Cereal) && Same(O.Plough, N.Plough)
			&& Same(O.Stubble, N.Stubble) && Same(O.Fallow, N.Fallow) && Same(O.Bright, N.Bright) && Same(O.Conifer, N.Conifer)
			&& Same(O.Broadleaf, N.Broadleaf) && Same(O.Hedge, N.Hedge) && Same(O.Garden, N.Garden) && Same(O.Grass, N.Grass) && Same(O.Bare, N.Bare);
		for (int K = 0; K < 7; ++K)
		{
			bOk = bOk && Same(O.Share[K], N.Share[K]);
		}
		return bOk;
	}

	/** Each steady paint and scale AirLand painted before the climates, at the line it stood on in b519bae2's AirLand.cpp. */
	bool OldLay(const AirLandClimate::Lay& L, std::string& Why)
	{
		struct Row
		{
			const char* Where;
			bool bOk;
		};
		const Row Rows[] = {
			{ "scales 1 (Character's shares, blocks and strips, the churches)", L.Hedges == 1.0 && L.Strips == 1.0 && L.Lengths == 1.0 && L.Blocks == 1.0 && L.Forest == 1.0 && L.Plant == 1.0 && L.Villages == 1.0 && L.Churches == 1.0 },
			{ "farmstead roofs (:1548, 0.7 of them red tile)", L.FarmTile == 0.7 && Same(L.Tile, 126, 70, 56) && Same(L.Thatch, 104, 86, 70) },
			{ "village roofs (:1827)", Same(L.Roofs[0], 102, 76, 64) && Same(L.Roofs[1], 94, 84, 72) && Same(L.Roofs[2], 86, 84, 86) },
			{ "the farm track (:1757)", Same(L.Track, 140, 130, 108) },
			{ "the forest's rides (:1720)", Same(L.Ride, 104, 100, 86) },
			{ "the ditches (:1753)", Same(L.Ditch, 70, 76, 64) && Same(L.MeadowDitch, 58, 72, 70) },
			{ "the meadow's ditch water (:1704)", Same(L.MeadowWater, 116, 126, 132) },
			{ "the farmstead's yard (:1546)", Same(L.Yard, 112, 104, 92) },
			{ "the country road (:2653)", Same(L.Lane, 136, 128, 114) },
			{ "the river's water (:2621)", Same(L.River, 50, 60, 66) },
			{ "the sea and its shallows (:2562)", Same(L.SeaDeep, 40, 62, 76) && Same(L.SeaShallow, 70, 88, 88) },
			{ "the flats (:2565) and the shore (:2609)", Same(L.Flats, 126, 120, 104) && Same(L.Shore, 132, 126, 104) },
			{ "the plain board's sheets (AirBattle.cpp:1817, :1896)", Same(L.SeaSheet, 38, 62, 78) && Same(L.LandSheet, 92, 98, 70) },
		};
		bool bAll = true;
		for (const Row& R : Rows)
		{
			if (!R.bOk)
			{
				Why += std::string(Why.empty() ? "" : "; ") + R.Where;
				bAll = false;
			}
		}
		return bAll;
	}

	void PartA()
	{
		std::printf("A. Europe unchanged\n");
		const Target Europe[] = {
			{ "Bremen", 53.08, 8.80 }, { "Hamburg", 53.55, 9.99 }, { "Berlin", 52.52, 13.40 }, { "Essen", 51.46, 7.01 },
			{ "Cologne", 50.94, 6.96 }, { "Schweinfurt", 50.05, 10.23 }, { "Munich", 48.14, 11.58 }, { "Vienna", 48.21, 16.37 },
			{ "London", 51.51, -0.13 }, { "Coventry", 52.41, -1.51 }, { "Paris", 48.86, 2.35 }, { "Lorient", 47.75, -3.37 },
			{ "Rotterdam", 51.92, 4.48 }, { "Warsaw", 52.23, 21.01 }, { "Oslo", 59.91, 10.75 }, { "Leningrad", 59.94, 30.31 },
			{ "Moscow", 55.76, 37.62 }, { "Kiev", 50.45, 30.52 }, { "Stalingrad", 48.71, 44.51 }, { "Ploesti", 44.94, 26.02 },
			{ "Rome", 41.90, 12.50 }, { "Naples", 40.85, 14.27 }, { "Malta", 35.90, 14.51 }, { "Tobruk", 32.08, 23.96 },
			{ "Alexandria", 31.20, 29.92 }, { "Athens", 37.98, 23.73 }, { "Narvik", 68.44, 17.43 },
			{ "a place not known", NaN, NaN }, { "a latitude without a longitude", 53.08, NaN },
		};
		int Places = 0, Months = 0;
		bool bAllNorth = true, bAllMonth = true, bAllPaint = true, bAllLay = true;
		std::string LayWhy;
		for (const Target& T : Europe)
		{
			++Places;
			for (int M = 1; M <= 12; ++M)
			{
				++Months;
				const AirLandClimate::Ground G = AirLandClimate::Choose(T.Lat, T.Lon, M);
				if (G.C != AirLandClimate::Climate::North)
				{
					std::printf("    %s in month %d: %s\n", T.Name, M, AirLandClimate::NameOf(G.C));
					bAllNorth = false;
				}
				if (G.SeasonMonth != M)
				{
					bAllMonth = false;
				}
				if (!SameSeason(Old::SeasonOf(M), G.S))
				{
					std::printf("    %s in month %d: the season is not b519bae2's to the bit\n", T.Name, M);
					bAllPaint = false;
				}
				std::string Why;
				if (!OldLay(G.L, Why))
				{
					LayWhy = Why;
					bAllLay = false;
				}
			}
		}
		// (and the months out of range, as SeasonOf clamped them)
		for (const int M : { -3, 0, 13, 40 })
		{
			bAllPaint = bAllPaint && SameSeason(Old::SeasonOf(M), AirLandClimate::Choose(53.08, 8.80, M).S) && SameSeason(Old::SeasonOf(M), AirLandClimate::Choose(NaN, NaN, M).S);
		}
		char Buf[200];
		std::snprintf(Buf, sizeof(Buf), "%d European targets and the unknown place, %d months: every one northern farmland", Places, Months);
		Check(bAllNorth, Buf);
		Check(bAllMonth, "  ... its season the month itself (none flipped)");
		Check(bAllPaint, "  ... every season's twelve inks, seven shares and bareness b519bae2's SeasonOf's, to the bit (and the months out of range)");
		Check(bAllLay, "  ... every steady paint and scale of the lie AirLand's literal of before" + (LayWhy.empty() ? std::string() : " (not: " + LayWhy + ")"));
		Check(AirLandClimate::LayOf(AirLandClimate::Climate::North).Hedges == 1.0 && AirLandClimate::FourOf(AirLandClimate::Climate::North) == AirLandClimate::FourOf(AirLandClimate::Climate::Count),
			"northern farmland is the painter's fallback for a climate it does not know");
	}

	double ShareSum(const AirLandClimate::Paint& P)
	{
		double S = 0.0;
		for (const double V : P.Share) S += V;
		return S;
	}

	void PartB()
	{
		using AirLandClimate::Climate;
		std::printf("B. The far side's climates\n");
		struct Want
		{
			Target T;
			Climate C;
		};
		const Want Wants[] = {
			{ { "Chungking", 29.56, 106.55 }, Climate::RiceNorth }, { { "Manila", 14.60, 120.98 }, Climate::Tropic },
			{ { "Rangoon", 16.84, 96.17 }, Climate::RiceSouth }, { { "Singapore", 1.29, 103.85 }, Climate::Tropic },
			{ { "Darwin", -12.46, 130.84 }, Climate::Savanna }, { { "Tokyo", 35.68, 139.69 }, Climate::RiceNorth },
			{ { "Osaka", 34.69, 135.50 }, Climate::RiceNorth }, { { "Shanghai", 31.23, 121.47 }, Climate::RiceNorth },
			{ { "Seoul", 37.57, 126.98 }, Climate::RiceNorth }, { { "Pyongyang", 39.02, 125.75 }, Climate::RiceNorth },
			{ { "Peking", 39.90, 116.40 }, Climate::NorthChina }, { { "Tientsin", 39.13, 117.20 }, Climate::NorthChina },
			{ { "Mukden", 41.80, 123.43 }, Climate::NorthChina }, { { "Hong Kong", 22.32, 114.17 }, Climate::RiceSouth },
			{ { "Canton", 23.13, 113.26 }, Climate::RiceSouth }, { { "Hanoi", 21.03, 105.85 }, Climate::RiceSouth },
			{ { "Saigon", 10.82, 106.63 }, Climate::RiceSouth }, { { "Bangkok", 13.75, 100.50 }, Climate::RiceSouth },
			{ { "Calcutta", 22.57, 88.36 }, Climate::RiceSouth }, { { "Batavia", -6.21, 106.85 }, Climate::RiceSouth },
			{ { "Surabaya", -7.25, 112.75 }, Climate::RiceSouth }, { { "Lahore", 31.55, 74.34 }, Climate::DryPlain },
			{ { "Karachi", 24.86, 67.01 }, Climate::DryPlain }, { { "Bombay", 19.08, 72.88 }, Climate::DryPlain },
			{ { "Colombo", 6.93, 79.86 }, Climate::Tropic }, { { "Kuala Lumpur", 3.14, 101.69 }, Climate::Tropic },
			{ { "Palembang", -2.99, 104.76 }, Climate::Tropic }, { { "Balikpapan", -1.27, 116.83 }, Climate::Tropic },
			{ { "Rabaul", -4.20, 152.17 }, Climate::Tropic }, { { "Truk", 7.42, 151.78 }, Climate::Tropic },
			{ { "Port Moresby", -9.44, 147.18 }, Climate::Tropic }, { { "Guam", 13.44, 144.79 }, Climate::Tropic },
			{ { "Wake", 19.28, 166.65 }, Climate::Tropic }, { { "Honolulu", 21.31, -157.86 }, Climate::Tropic },
			{ { "Sydney", -33.87, 151.21 }, Climate::North }, { { "Sapporo", 43.06, 141.35 }, Climate::North },
		};
		bool bAll = true;
		for (const Want& W : Wants)
		{
			const AirLandClimate::Ground G = AirLandClimate::Choose(W.T.Lat, W.T.Lon, 12);
			std::printf("    %-13s %7.2f %8.2f  %s\n", W.T.Name, W.T.Lat, W.T.Lon, AirLandClimate::Line(G).c_str());
			if (G.C != W.C)
			{
				std::printf("    FAIL %s: wanted %s\n", W.T.Name, AirLandClimate::NameOf(W.C));
				bAll = false;
			}
		}
		Check(bAll, "every far-side target in the country the climate table puts it in (Hokkaido and Sydney northern farmland)");

		// The tropics: no winter, no hedges, laterite tracks.
		bool bNoWinter = true, bNoHedge = true, bRed = true, bShares = true;
		for (int K = 0; K < static_cast<int>(Climate::Count); ++K)
		{
			const Climate C = static_cast<Climate>(K);
			const AirLandClimate::Paint* Four = AirLandClimate::FourOf(C);
			for (int S = 0; S < 4; ++S)
			{
				const double Sum = ShareSum(Four[S]);
				if (Sum < 0.97 || Sum > 1.0 + 1e-9)
				{
					std::printf("    %s season %d: shares %.3f\n", AirLandClimate::NameOf(C), S, Sum);
					bShares = false;
				}
			}
			if (C == Climate::North)
			{
				continue;
			}
			const AirLandClimate::Lay L = AirLandClimate::LayOf(C);
			bNoHedge = bNoHedge && L.Hedges == 0.0;
			if (C == Climate::Tropic || C == Climate::Savanna)
			{
				for (int M = 1; M <= 12; ++M)
				{
					bNoWinter = bNoWinter && AirLandClimate::Blend(Four, M).Bare == 0.0;
				}
				bRed = bRed && L.Track.R >= L.Track.G + 50 && L.Lane.R >= L.Lane.G + 50;
			}
		}
		Check(bShares, "every season's crop shares a whole (0.97 to 1; root takes the rest)");
		Check(bNoHedge, "no hedged fields outside northern farmland");
		Check(bNoWinter, "the wet and the dry tropics never in winter: no bare trees in any month");
		Check(bRed, "the tropics' tracks and lanes red laterite");
		{
			const AirLandClimate::Season North = AirLandClimate::Choose(53.08, 8.80, 6).S;
			const AirLandClimate::Season Wet = AirLandClimate::Choose(1.29, 103.85, 6).S;
			Check(!(Wet.Conifer.R == North.Conifer.R && Wet.Conifer.G == North.Conifer.G) && Wet.Conifer.G > 70.0f,
				"the tropics' darker stands are rubber and palm estates, not the north's green-black conifers");
		}

		// Rice: water-bright when flooded. A paddy standing in water takes the sky: grey-blue, its blue not below its red.
		auto Flooded = [](const AirLandClimate::Season& S) { return S.Plough.B >= S.Plough.R && S.Plough.B > 120.0f && S.Share[2] >= 0.3; };
		{
			const AirLandClimate::Season Rangoon7 = AirLandClimate::Choose(16.84, 96.17, 7).S, Rangoon4 = AirLandClimate::Choose(16.84, 96.17, 4).S;
			const AirLandClimate::Season Rangoon12 = AirLandClimate::Choose(16.84, 96.17, 12).S;
			Check(Flooded(Rangoon7) && !Flooded(Rangoon4) && Rangoon12.Share[3] >= 0.4,
				"Rangoon: the paddies flooded and water-bright in July, dry in April, cut stubble in December");
			const AirLandClimate::Season Tokyo5 = AirLandClimate::Choose(35.68, 139.69, 5).S, Tokyo1 = AirLandClimate::Choose(35.68, 139.69, 1).S;
			const AirLandClimate::Season Tokyo10 = AirLandClimate::Choose(35.68, 139.69, 10).S;
			Check(Flooded(Tokyo5) && !Flooded(Tokyo1) && Tokyo1.Bare > 0.5 && Tokyo10.Share[5] >= 0.3 && Tokyo10.Bright.R > Tokyo10.Bright.B + 60.0f,
				"Tokyo: flooded for the transplanting in May, drained with bare trees in January, gold in October");
			const AirLandClimate::Season Peking10 = AirLandClimate::Choose(39.90, 116.40, 10).S, Peking1 = AirLandClimate::Choose(39.90, 116.40, 1).S;
			Check(Peking10.Bright.R > Peking10.Bright.G + 40.0f && Peking1.Bare == 1.0 && Peking1.Plough.R > 140.0f,
				"Peking: the ripe kaoliang red-brown in October, bare trees over buff loess in January");
		}

		// The south: the other season.
		{
			const AirLandClimate::Ground Dec = AirLandClimate::Choose(-12.46, 130.84, 12);
			const AirLandClimate::Ground Jul = AirLandClimate::Choose(-12.46, 130.84, 7);
			const AirLandClimate::Season Wet = AirLandClimate::Blend(AirLandClimate::FourOf(Climate::Savanna), 6);
			Check(Dec.bSouth && Dec.SeasonMonth == 6 && SameBits(Dec.S, Wet) && Dec.S.Pasture.G > Dec.S.Pasture.R,
				"Darwin in December: south of the equator, painted as the north's June, the wet's green grass");
			Check(Jul.SeasonMonth == 1 && Jul.S.Pasture.R > Jul.S.Pasture.G, "Darwin in July: the north's January, the dry's straw");
			const AirLandClimate::Ground Syd = AirLandClimate::Choose(-33.87, 151.21, 7);
			Check(Syd.C == Climate::North && Syd.SeasonMonth == 1 && SameBits(Syd.S, AirLandClimate::Blend(AirLandClimate::FourOf(Climate::North), 1)),
				"Sydney in July: northern farmland in its winter (the north's January)");
			bool bAllFlip = true;
			for (int M = 1; M <= 12; ++M)
			{
				bAllFlip = bAllFlip && AirLandClimate::SeasonMonthOf(-20.0, M) == (M + 5) % 12 + 1 && AirLandClimate::SeasonMonthOf(20.0, M) == M
					&& AirLandClimate::SeasonMonthOf(-20.0, AirLandClimate::SeasonMonthOf(-20.0, M)) == M;
			}
			Check(bAllFlip, "the south's month six away from the north's, both ways, as LandScape's LeaflessOf turns it");
		}
	}
#endif

#ifdef AIR_GROUND_PAINT
	std::string ReadAll(const char* Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream S;
		S << In.rdbuf();
		return S.str();
	}

	uint64_t Fnv(const uint8_t* P, size_t N, uint64_t H = 0xcbf29ce484222325ull)
	{
		for (size_t K = 0; K < N; ++K)
		{
			H = (H ^ P[K]) * 0x100000001b3ull;
		}
		return H;
	}

	/** A sample of a painter's ground: 24 bands of 4 rows in each picture, and its tally. bRims: with the pictures' edges
	 * painted ever coarser, as the game has them; without, sharp to the edge, as b519bae2 painted them. */
	std::string PaintLine(const AirLand::Place& P, const std::string& Plans, [[maybe_unused]] bool bRims = false)
	{
		const AirLand::Painter Painter(P, Plans);
		const std::vector<AirLand::Frame> Frames = AirLand::Frames(P);
		std::string Out;
		char Buf[160];
		for (size_t K = 0; K < Frames.size(); ++K)
		{
			AirLand::Frame F = Frames[K];
#ifndef AIR_GROUND_BASE
			F.Rim = bRims ? F.Rim : 0.0;
#endif
			std::vector<uint8_t> Rgba(static_cast<size_t>(F.W) * F.H * 4, 0);
			std::vector<float> Heights(static_cast<size_t>(F.W) * F.H, 0.0f);
			uint64_t H = 0xcbf29ce484222325ull;
			for (int B = 0; B < 24; ++B)
			{
				const int Row0 = (F.H - 4) * B / 23;
				Painter.PaintRows(F, Row0, Row0 + 4, Rgba.data(), Heights.data());
				H = Fnv(Rgba.data() + static_cast<size_t>(Row0) * F.W * 4, static_cast<size_t>(F.W) * 16, H);
				H = Fnv(reinterpret_cast<const uint8_t*>(Heights.data() + static_cast<size_t>(Row0) * F.W), static_cast<size_t>(F.W) * 4 * sizeof(float), H);
			}
			std::snprintf(Buf, sizeof(Buf), " %016llx", static_cast<unsigned long long>(H));
			Out += Buf;
		}
		const AirLand::Tally& T = Painter.Laid();
		std::snprintf(Buf, sizeof(Buf), " | plan %s villages %d links %d bridges %d spires %d segments %d coast %d", T.Plan.c_str(), T.Villages, T.Links, T.Bridges, T.Spires, T.Segments, T.bCoast ? 1 : 0);
		return Out + Buf;
	}

#ifndef AIR_GROUND_BASE
	/** Some 256 rows of each picture, painted and shaded in bands of so many rows. */
	uint64_t BandsHash(const AirLand::Painter& Painter, const AirLand::Place& P, int PaintEach, int ShadeEach)
	{
		uint64_t H = 0xcbf29ce484222325ull;
		for (const AirLand::Frame& F : AirLand::Frames(P))
		{
			const int From = F.H / 2 - 128, To = From + 256;
			std::vector<uint8_t> Rgba(static_cast<size_t>(F.W) * F.H * 4, 0);
			std::vector<float> Heights(static_cast<size_t>(F.W) * F.H, 0.0f);
			for (int Row = From; Row < To; Row += PaintEach)
			{
				Painter.PaintRows(F, Row, std::min(To, Row + PaintEach), Rgba.data(), Heights.data());
			}
			if (AirLand::Painter::Shades(F))
			{
				for (int Row = From; Row < To; Row += ShadeEach)
				{
					Painter.ShadeRows(F, Row, std::min(To, Row + ShadeEach), Rgba.data(), Heights.data());
				}
			}
			H = Fnv(Rgba.data(), Rgba.size(), H);
			H = Fnv(reinterpret_cast<const uint8_t*>(Heights.data()), Heights.size() * sizeof(float), H);
		}
		return H;
	}
#endif

	int Paint(const char* RecordingPath, const char* TownsPath, const char* ExpectedPath, [[maybe_unused]] const char* RimsPath)
	{
		AirFeed::Recording Rec;
		std::string Error;
		if (!AirFeed::ReadRecording(ReadAll(RecordingPath), Rec, Error))
		{
			std::fprintf(stderr, "%s: %s\n", RecordingPath, Error.c_str());
			return 2;
		}
		const std::string Plans = ReadAll(TownsPath);
		const AirFeed::Sky& B = Rec.Board;
		AirLand::Place Base;
		Base.AimX = B.TargetX;
		Base.AimY = B.TargetY;
		Base.NorthX = B.NorthX;
		Base.NorthY = B.NorthY;
		Base.Name = B.PlaceName;
		Base.Seed = Rec.Seed;
		Base.Land = B.Land;
		Base.Rivers = B.Rivers;
		if (std::isfinite(B.Latitude))
		{
			AirLand::SunAt(B.Latitude, B.Month + 1, 12.5, Base.NorthX, Base.NorthY, Base.SunX, Base.SunY, Base.SunZ);
		}
		std::vector<std::string> Lines;
		const int Months[] = { B.Month + 1, 2, 5, 8, 11 }; // (and the four months a season turns to the next in)
		const char* Terrains[] = { "plains", "forest", "hills", "marsh" };
		for (const int M : Months)
		{
			for (const char* Tr : Terrains)
			{
				if (M != B.Month + 1 && Tr != Terrains[0])
				{
					continue; // (the four terrains in the recording's month; the other months on its plains)
				}
				for (int Given = 0; Given < 2; ++Given)
				{
					AirLand::Place P = Base;
					P.Month = M;
					P.Terrain = Tr;
#ifndef AIR_GROUND_BASE
					if (Given)
					{
						P.Latitude = 53.08;
						P.Longitude = 8.80;
					}
#endif
					char Head[120];
					std::snprintf(Head, sizeof(Head), "%s month %d %s%s:", B.PlaceName.c_str(), M, Tr, Given ? ", its place given" : "");
					Lines.push_back(std::string(Head) + PaintLine(P, Plans));
					std::printf("%s\n", Lines.back().c_str());
				}
			}
		}
		int Status = 0;
		if (ExpectedPath)
		{
			std::vector<std::string> Want;
			std::istringstream In(ReadAll(ExpectedPath));
			for (std::string L; std::getline(In, L);)
			{
				if (!L.empty() && L[0] != '#') Want.push_back(L);
			}
			// (the base knows no place on the earth: its "place given" lines are its own unplaced ones, so each line of
			// this build, given or not, is held to the base's line for its month and terrain)
			bool bSame = Want.size() == Lines.size();
			for (size_t K = 0; bSame && K < Lines.size(); ++K)
			{
				const std::string Mine = Lines[K].substr(Lines[K].find(':'));
				const std::string Theirs = Want[K].substr(Want[K].find(':'));
				if (Mine != Theirs)
				{
					std::printf("  FAIL %s\n       b519bae2%s\n", Lines[K].c_str(), Theirs.c_str());
					bSame = false;
				}
			}
			std::printf("  %s Bremen's ground, with its place on the earth given and without, in %zu paintings: b519bae2's to the byte\n", bSame ? "ok  " : "FAIL", Lines.size());
			if (!bSame) Status = 1;
#ifndef AIR_GROUND_BASE
			// The same board as Singapore's and as Darwin's: another country.
			const AirLand::Place Home = [&] { AirLand::Place P = Base; P.Month = 12; P.Terrain = "plains"; return P; }();
			const std::string Europe = PaintLine(Home, Plans, true);
			std::vector<std::string> Rims = { B.PlaceName + ":" + Europe };
			std::printf("  %s in December with its pictures' rims:%s\n", B.PlaceName.c_str(), Europe.c_str());
			bool bOther = true;
			for (const Target& T : { Target{ "Singapore", 1.29, 103.85 }, Target{ "Darwin", -12.46, 130.84 }, Target{ "Chungking", 29.56, 106.55 } })
			{
				AirLand::Place P = Base;
				P.Month = 12;
				P.Terrain = "plains";
				P.Latitude = T.Lat;
				P.Longitude = T.Lon;
				const std::string Line = PaintLine(P, Plans, true);
				Rims.push_back(std::string(T.Name) + ":" + Line);
				const AirLand::Painter Painter(P, Plans);
				std::printf("  %s as %s in December (%s):%s\n", B.PlaceName.c_str(), T.Name, Painter.Laid().Climate.c_str(), Line.c_str());
				bOther = bOther && Line.substr(0, 54) != Europe.substr(0, 54);
			}
			std::printf("  %s the board painted as Singapore's, Darwin's and Chungking's is not Bremen's\n", bOther ? "ok  " : "FAIL");
			if (!bOther) Status = 1;
			if (RimsPath)
			{
				std::vector<std::string> WantRims;
				std::istringstream InRims(ReadAll(RimsPath));
				for (std::string L; std::getline(InRims, L);)
				{
					if (!L.empty() && L[0] != '#') WantRims.push_back(L);
				}
				const bool bRims = Rims == WantRims;
				std::printf("  %s these four with their rims: 54767a26's to the byte\n", bRims ? "ok  " : "FAIL");
				if (!bRims) Status = 1;
			}
			const AirLand::Painter Banded(Home, Plans);
			const uint64_t Whole = BandsHash(Banded, Home, 256, 256), Mid = BandsHash(Banded, Home, 32, 64), Small = BandsHash(Banded, Home, 2, 32);
			std::printf("  %s 256 rows of each picture whole, by 32 and by 2: the same bytes (%016llx)\n", Whole == Mid && Whole == Small ? "ok  " : "FAIL", static_cast<unsigned long long>(Whole));
			if (Whole != Mid || Whole != Small) Status = 1;
#endif
		}
		return Status;
	}
#endif
}

int main(int Argc, char** Argv)
{
	if (Argc >= 4 && std::strcmp(Argv[1], "--paint") == 0)
	{
#ifdef AIR_GROUND_PAINT
		return Paint(Argv[2], Argv[3], Argc >= 5 ? Argv[4] : nullptr, Argc >= 6 ? Argv[5] : nullptr);
#else
		std::fprintf(stderr, "built without the painter (AIR_GROUND_PAINT)\n");
		return 2;
#endif
	}
#ifndef AIR_GROUND_BASE
	PartA();
	PartB();
	std::printf("air_ground: %s (%d failed)\n", Fails ? "FAILED" : "all passed", Fails);
	return Fails ? 1 : 0;
#else
	return 2;
#endif
}
