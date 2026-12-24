#pragma once

#include "Battle/AirHullPack.h"

#include <array>
#include <cstdio>

/**
 * What each new B-17 wears that no other of the raid does (Brian, 23 December 2026, of a picture of nine of her: "i want
 * the individuality of each bomber to be shown", and "where is the bomber group division symbols on the tail"), in plain
 * C++ so the cloud test (Tools/air_show/air_hull_test.cpp) reads what the game reads: her group's letter on the white
 * square or triangle of its division (the shape itself is laid with her file's marks, so that it is there far off too), on
 * both sides of her fin and on her starboard wing; under it her serial number and her own letter in yellow; her squadron's two letters and
 * her own on her sides; the tally of her raids by her nose; and the panels her ground crew has mended. All of it is laid on
 * the skin that is seen (AirHullPack::Layer) and shares its dirt and its seams. Her nose art and her name are
 * Battle/AirNoseArt's. Shown, never counted: nothing in the battle reads it back, and none of it goes by the year.
 *
 * The US 3rd Air Division marked its groups with a white square, the 1st with a white triangle, 80 inches wide, the group's
 * letter on it; a group the battle names by its number, "303rd Bomb Group", wears its own letter and its own squadrons' (the
 * lists of the 303rd's association, 303rdbg.com, and of USAAF squadron codes, read 23 December 2026). Any other flies under
 * one of the squares. Which aircraft wears which letter, number, tally and patch is made up here.
 */
namespace AirHullOwn
{
	using AirHullPack::Layer;
	using AirHullPack::Painted;
	using AirHullPack::Skin;
	using AirHullPack::V3;

	struct Rgb
	{
		uint8_t R = 0, G = 0, B = 0;
	};
	/** Paint as it is after a winter outdoors, never clean: the blue-black of a group's letter, the yellow of the numbers,
	 * the grey of the codes; a panel in fresh olive and in primer. */
	constexpr Rgb Dark{ 28, 31, 40 }, Yellow{ 158, 117, 34 }, Grey{ 142, 143, 134 }, Olive{ 42, 45, 29 }, Primer{ 80, 84, 47 };

	struct Wear
	{
		/** Her group's letter, her squadron's two, her own. */
		char Group = 'D';
		/** On a triangle, not a square. */
		bool bTriangle = false;
		std::string Squadron = "LD";
		char Letter = 'A';
		std::string Serial;
		/** How worn she is (DirtOf), and the raids on her tally. */
		int Look = 0, Raids = 0;
		uint32_t Seed = 0;
	};

	/** A share from 0 to 1 of a seed, another for each Nth. */
	inline double Share(uint32_t Seed, uint32_t Nth)
	{
		uint32_t H = Seed * 2654435761u ^ (Nth + 1u) * 2246822519u;
		H ^= H >> 15;
		H *= 3266489917u;
		H ^= H >> 13;
		H *= 668265263u;
		H ^= H >> 16;
		return static_cast<double>(H) / 4294967296.0;
	}

	/** A group of the war that flew her: its number, whether on a triangle, its letter and its squadrons' codes, in order. */
	struct Real
	{
		int Number;
		bool bTriangle;
		char Letter;
		const char* Squadrons[4];
	};
	/** The one a battle's group is by its name, "303rd Bomb Group" or "303rd Bombardment Group"; null for any other. */
	inline const Real* Named(const std::string& Name)
	{
		static const Real All[] = {
			{ 91, true, 'A', { "LG", "OR", "DF", "LL" } }, { 92, true, 'B', { "NV", "JW", "UX", "PY" } }, { 303, true, 'C', { "VK", "BN", "PU", "GN" } }, { 305, true, 'G', { "WF", "XK", "KY", "JJ" } },
			{ 306, true, 'H', { "GY", "BO", "WW", "RD" } }, { 351, true, 'J', { "YB", "RQ", "TU", "DS" } }, { 379, true, 'K', { "WA", "FR", "LF", "FO" } }, { 381, true, 'L', { "VE", "VP", "GD", "MS" } },
			{ 384, true, 'P', { "SU", "JD", "BK", "SO" } }, { 401, true, 'S', { "SC", "IN", "IW", "IY" } }, { 94, false, 'A', { "QE", "XM", "TS", "GL" } }, { 95, false, 'B', { "BG", "OE", "ET", "QW" } },
			{ 96, false, 'C', { "AW", "BX", "QJ", "MZ" } }, { 100, false, 'D', { "LN", "EP", "LD", "XR" } }, { 390, false, 'J', { "BI", "CC", "DI", "FC" } }, { 447, false, 'K', { "CQ", "IE", "IF", "IP" } } };
		size_t At = Name.find_first_of("0123456789");
		// (its nation's word may stand before the number, "American 303rd Bomb Group"; nothing with "Fighter" in it is hers)
		if (At == std::string::npos || Name.find("Bomb", At) == std::string::npos || Name.find("Group", At) == std::string::npos) return nullptr;
		int Number = 0;
		for (; At < Name.size() && Name[At] >= '0' && Name[At] <= '9' && Number < 10000; ++At) Number = Number * 10 + (Name[At] - '0');
		for (const Real& Each : All)
		{
			if (Each.Number == Number) return &Each;
		}
		return nullptr;
	}
	inline bool OnTriangle(const std::string& Name)
	{
		const Real* Each = Named(Name);
		return Each && Each->bTriangle;
	}

	/**
	 * How dirty each is. Brian, 23 December 2026: "dont have all the planes the same levels of dirty. i dont want them all to
	 * look exactly the same"; and of the first dozen, which ran from nearly new to filthy, each in a paint of its own: "the
	 * bombers look to dirty and mismatched now". So they are one squadron: the same paint, as light as one another within a
	 * twentieth, all of them cleaner than the sheets are painted (none spotless: "gritty and dark not pristine"), and what
	 * differs is small and close up: a little more soot on this one's engine, a few more chips on that one's wing.
	 * Worn is how much of the sheets' dirt, soot, chips and fading she has (M_AirHull's "HullWorn": -1 nearly none, 0 as they
	 * are painted, over 0 more), Lean how far that sways across her, Phase where, so that no two have the same engine
	 * sootiest; Tone keeps them as light as one another (less dirt leaves more light); Marks and Through her stars and
	 * letters, how white they still are and how much of the dirt shows on them; Raids the fewest and the most on the tally by
	 * her nose. In the order a group flies them: each a little cleaner or dirtier than the one before.
	 */
	struct Dirt
	{
		float Worn, Lean, Phase, Tone, Marks, Through;
		int Raids[2];
	};
	/** How white her stars and letters are on one as worn as the sheets are painted (AirHull::FLook's own). */
	inline constexpr float MarksPainted = 0.68f;
	inline constexpr int Dirts = 12;
	inline constexpr Dirt DirtOf[Dirts] = {
		{ -0.56f, 0.14f, 0.10f, 0.90f, 0.76f, 0.72f, { 20, 29 } },
		{ -0.78f, 0.10f, 0.35f, 0.85f, 0.81f, 0.62f, { 5, 14 } },
		{ -0.34f, 0.18f, 0.60f, 0.95f, 0.71f, 0.82f, { 35, 44 } },
		{ -0.66f, 0.16f, 0.85f, 0.90f, 0.78f, 0.68f, { 14, 23 } },
		{ -0.52f, 0.20f, 0.25f, 0.89f, 0.75f, 0.74f, { 23, 32 } },
		{ -0.74f, 0.10f, 0.05f, 0.88f, 0.80f, 0.64f, { 8, 17 } },
		{ -0.44f, 0.18f, 0.50f, 0.93f, 0.73f, 0.78f, { 29, 38 } },
		{ -0.30f, 0.16f, 0.90f, 0.93f, 0.70f, 0.84f, { 38, 47 } },
		{ -0.70f, 0.12f, 0.70f, 0.89f, 0.79f, 0.66f, { 11, 20 } },
		{ -0.40f, 0.20f, 0.15f, 0.94f, 0.72f, 0.80f, { 32, 41 } },
		{ -0.62f, 0.14f, 0.40f, 0.87f, 0.77f, 0.70f, { 17, 26 } },
		{ -0.48f, 0.18f, 0.80f, 0.90f, 0.74f, 0.76f, { 26, 35 } } };
	/** Which of them the bomber of that key is: neighbours in a box have keys that follow one another, and never the same. */
	inline int DirtFor(int Key)
	{
		const int K = std::max(0, Key);
		return (K + K / Dirts * 5) % Dirts;
	}
	/** How far across her a place is, 0 her port wing's tip to 255 her starboard's, on the slant, so that her nose and her tail
	 * are two places too (her file's metres, X ahead and Y to starboard): each point's alpha, which M_AirHull's sway reads. Half
	 * is how far that reaches to one side: hers, or another aircraft's (AirHullKinds::HalfOf). */
	inline uint8_t Across(double X, double Y, double Half = 24.0) { return static_cast<uint8_t>(std::lround(std::clamp((Y + 0.55 * X + Half) / (2.0 * Half), 0.0, 1.0) * 255.0)); }

	/** What the Nth bomber of a group wears, counted from its first: the same for the same two. Four squadrons of six make a
	 * group as it flew, so each 24 of a bigger one are a group of their own, with its letter on their squares; in a raid of
	 * six groups of 72 no two are alike in their letters. One the battle names as a group of the war (Named) keeps its own
	 * letter and squadrons however many it sends: up to 96, and no two alike. Key is her own in the battle, which says how
	 * worn she is (without one, her place in the group). */
	inline Wear Of(int Group, int Nth, const std::string& Name = std::string(), int Key = -1)
	{
		struct Of3
		{
			char Letter;
			const char* Squadrons[4];
		};
		static const Of3 Groups[] = { { 'D', { "LD", "LN", "EP", "XR" } }, { 'A', { "QE", "XM", "TS", "GL" } }, { 'J', { "BI", "FC", "DI", "CC" } }, { 'B', { "BG", "OE", "ET", "QW" } },
			{ 'C', { "AW", "BX", "QJ", "MZ" } } };
		static const char Letters[] = "FKBRMDXGTAWNHSCYEPJLUVZO";
		constexpr int Many = 24, Kinds = 5;
		const int G = std::max(0, Group), N = std::max(0, Nth), Wing = G * 3 + N / Many;
		Wear W;
		W.Seed = static_cast<uint32_t>(G * 977 + N * 31 + 7);
		const Of3& Each = Groups[Wing % Kinds];
		W.Group = Each.Letter;
		// (a squadron flies together: six of a box, then the next)
		W.Squadron = Each.Squadrons[(N % Many / 6 + Wing / Kinds) % 4];
		W.Letter = Letters[(N * 5 + Wing % Kinds * 7) % Many];
		if (const Real* Flown = Named(Name))
		{
			const int Squadron = N % Many / 6;
			W.Group = Flown->Letter;
			W.bTriangle = Flown->bTriangle;
			W.Squadron = Flown->Squadrons[Squadron];
			W.Letter = Letters[((N / Many * 6 + N % 6) * 5 + Squadron * 7) % Many];
		}
		char Text[16];
		// (the last figure of the year she was ordered, and her number: a run of blocks, never two alike in a group)
		std::snprintf(Text, sizeof(Text), "2%05d", 29000 + (G * 131 + N * 37) % 3000 + static_cast<int>(Share(W.Seed, 1) * 3.0) * 3000);
		W.Serial = Text;
		// (as many raids as her paint has seen)
		W.Look = DirtFor(Key < 0 ? N : Key);
		const int(&Seen)[2] = DirtOf[W.Look].Raids;
		W.Raids = Seen[0] + static_cast<int>(Share(W.Seed, 2) * (Seen[1] - Seen[0] + 1));
		return W;
	}

	using Line = std::vector<std::array<double, 2>>;

	/** The strokes of a letter or a figure, on a box one wide and one and a half high, cut-cornered as a stencil's are. */
	inline const std::vector<Line>& StrokesOf(char Each)
	{
		static const std::unordered_map<char, std::vector<Line>> All = [] {
			std::unordered_map<char, std::vector<Line>> A;
			const Line Round = { { .5, 1.5 }, { .22, 1.5 }, { 0, 1.28 }, { 0, .22 }, { .22, 0 }, { .78, 0 }, { 1, .22 }, { 1, 1.28 }, { .78, 1.5 }, { .5, 1.5 } };
			const Line Bow = { { 0, 0 }, { 0, 1.5 }, { .78, 1.5 }, { 1, 1.28 }, { 1, .9 }, { .78, .68 }, { 0, .68 } };
			A['A'] = { { { 0, 0 }, { 0, 1.2 }, { .3, 1.5 }, { .7, 1.5 }, { 1, 1.2 }, { 1, 0 } }, { { 0, .66 }, { 1, .66 } } };
			A['B'] = { { { 0, 0 }, { 0, 1.5 }, { .78, 1.5 }, { 1, 1.3 }, { 1, .97 }, { .8, .78 }, { 0, .78 } }, { { .7, .78 }, { .8, .78 }, { 1, .58 }, { 1, .2 }, { .78, 0 }, { 0, 0 } } };
			A['C'] = { { { 1, 1.08 }, { 1, 1.28 }, { .78, 1.5 }, { .22, 1.5 }, { 0, 1.28 }, { 0, .22 }, { .22, 0 }, { .78, 0 }, { 1, .22 }, { 1, .42 } } };
			A['D'] = { { { 0, 0 }, { 0, 1.5 }, { .7, 1.5 }, { 1, 1.2 }, { 1, .3 }, { .7, 0 }, { 0, 0 } } };
			A['E'] = { { { 1, 1.5 }, { 0, 1.5 }, { 0, 0 }, { 1, 0 } }, { { 0, .77 }, { .8, .77 } } };
			A['F'] = { { { 1, 1.5 }, { 0, 1.5 }, { 0, 0 } }, { { 0, .77 }, { .8, .77 } } };
			A['G'] = { { { 1, 1.08 }, { 1, 1.28 }, { .78, 1.5 }, { .22, 1.5 }, { 0, 1.28 }, { 0, .22 }, { .22, 0 }, { .78, 0 }, { 1, .22 }, { 1, .7 }, { .55, .7 } } };
			A['H'] = { { { 0, 0 }, { 0, 1.5 } }, { { 1, 0 }, { 1, 1.5 } }, { { 0, .75 }, { 1, .75 } } };
			A['I'] = { { { .5, 0 }, { .5, 1.5 } } };
			A['J'] = { { { 1, 1.5 }, { 1, .22 }, { .78, 0 }, { .22, 0 }, { 0, .22 }, { 0, .5 } } };
			A['K'] = { { { 0, 0 }, { 0, 1.5 } }, { { 1, 1.5 }, { .06, .6 } }, { { .4, .92 }, { 1, 0 } } };
			A['L'] = { { { 0, 1.5 }, { 0, 0 }, { 1, 0 } } };
			A['M'] = { { { 0, 0 }, { 0, 1.5 }, { .5, .7 }, { 1, 1.5 }, { 1, 0 } } };
			A['N'] = { { { 0, 0 }, { 0, 1.5 }, { 1, 0 }, { 1, 1.5 } } };
			A['O'] = { Round };
			A['P'] = { Bow };
			A['Q'] = { Round, { { .6, .42 }, { 1.04, -.06 } } };
			A['R'] = { Bow, { { .5, .68 }, { 1, 0 } } };
			A['S'] = { { { 1, 1.12 }, { 1, 1.28 }, { .78, 1.5 }, { .22, 1.5 }, { 0, 1.28 }, { 0, .98 }, { .22, .77 }, { .78, .73 }, { 1, .52 }, { 1, .22 }, { .78, 0 }, { .22, 0 }, { 0, .22 }, { 0, .38 } } };
			A['T'] = { { { .5, 0 }, { .5, 1.5 } }, { { 0, 1.5 }, { 1, 1.5 } } };
			A['U'] = { { { 0, 1.5 }, { 0, .22 }, { .22, 0 }, { .78, 0 }, { 1, .22 }, { 1, 1.5 } } };
			A['V'] = { { { 0, 1.5 }, { .5, 0 }, { 1, 1.5 } } };
			A['W'] = { { { 0, 1.5 }, { .24, 0 }, { .5, .9 }, { .76, 0 }, { 1, 1.5 } } };
			A['X'] = { { { 0, 0 }, { 1, 1.5 } }, { { 0, 1.5 }, { 1, 0 } } };
			A['Y'] = { { { 0, 1.5 }, { .5, .72 }, { 1, 1.5 } }, { { .5, .78 }, { .5, 0 } } };
			A['Z'] = { { { 0, 1.5 }, { 1, 1.5 }, { 0, 0 }, { 1, 0 } } };
			A['0'] = { Round };
			A['1'] = { { { .55, 0 }, { .55, 1.5 } }, { { .55, 1.45 }, { .2, 1.18 } } };
			A['2'] = { { { 0, 1.12 }, { 0, 1.28 }, { .22, 1.5 }, { .78, 1.5 }, { 1, 1.28 }, { 1, .95 }, { 0, 0 }, { 1, 0 } } };
			A['3'] = { { { 0, 1.28 }, { .22, 1.5 }, { .78, 1.5 }, { 1, 1.28 }, { 1, .97 }, { .8, .78 }, { .4, .78 } }, { { .7, .78 }, { .8, .78 }, { 1, .58 }, { 1, .22 }, { .78, 0 }, { .22, 0 }, { 0, .22 } } };
			A['4'] = { { { .74, 0 }, { .74, 1.5 }, { 0, .42 }, { 1.05, .42 } } };
			A['5'] = { { { 1, 1.5 }, { 0, 1.5 }, { 0, .9 }, { .76, .9 }, { 1, .68 }, { 1, .22 }, { .78, 0 }, { .22, 0 }, { 0, .22 } } };
			A['6'] = { { { 1, 1.28 }, { .78, 1.5 }, { .22, 1.5 }, { 0, 1.28 }, { 0, .22 }, { .22, 0 }, { .78, 0 }, { 1, .22 }, { 1, .62 }, { .8, .84 }, { 0, .84 } } };
			A['7'] = { { { 0, 1.5 }, { 1, 1.5 }, { .35, 0 } } };
			A['8'] = { Round, { { 0, .77 }, { 1, .77 } } };
			A['9'] = { { { 0, .22 }, { .22, 0 }, { .78, 0 }, { 1, .22 }, { 1, 1.28 }, { .78, 1.5 }, { .22, 1.5 }, { 0, 1.28 }, { 0, .88 }, { .2, .66 }, { 1, .66 } } };
			return A;
		}();
		static const std::vector<Line> None;
		const auto Found = All.find(Each);
		return Found == All.end() ? None : Found->second;
	}

	/** A flat place on her to write on: its middle, the way it faces, up, and to the right as it is read. */
	struct Board
	{
		V3 At, Out, Up, Right;
	};
	/** One on her side or her fin (Hand 1 her starboard, -1 her port: read from outside, her nose to the right or the left),
	 * and one on top of a wing, read with her nose up. */
	inline Board Side(double X, double Z, double Hand, double Y) { return { { X, Hand * Y, Z }, { 0.0, Hand, 0.0 }, { 0.0, 0.0, 1.0 }, { Hand, 0.0, 0.0 } }; }
	inline Board Top(double X, double Y, double Z) { return { { X, Y, Z }, { 0.0, 0.0, 1.0 }, { 1.0, 0.0, 0.0 }, { 0.0, 1.0, 0.0 } }; }

	/** A flat piece of paint, its corners in order round it, right and up of the board's middle, with so many coats under it. */
	inline void Fill(Layer& Brush, const Board& B, const std::vector<std::array<double, 2>>& Round, const Rgb& Ink, int Coats)
	{
		const auto Put = [&](const std::array<double, 2>& P)
		{
			Painted Each;
			Each.At = B.At + B.Right * P[0] + B.Up * P[1];
			Each.Out = B.Out;
			Each.Rgb[0] = Ink.R;
			Each.Rgb[1] = Ink.G;
			Each.Rgb[2] = Ink.B;
			return Each;
		};
		for (size_t K = 1; K + 1 < Round.size(); ++K) Brush.LayMark(Put(Round[0]), Put(Round[K]), Put(Round[K + 1]), Coats);
	}

	/** What of a flat piece, its corners in order round it, lies past a line: Which 0 a line up and down at Along, 1 one across at
	 * it; bAbove what lies at more than Along, or what lies at less. */
	inline std::vector<std::array<double, 2>> Within(const std::vector<std::array<double, 2>>& Round, size_t Which, double Along, bool bAbove)
	{
		std::vector<std::array<double, 2>> Kept;
		for (size_t K = 0; K < Round.size(); ++K)
		{
			const auto &P = Round[K], &Q = Round[(K + 1) % Round.size()];
			const double A = bAbove ? P[Which] - Along : Along - P[Which], B = bAbove ? Q[Which] - Along : Along - Q[Which];
			if (A >= -1e-9) Kept.push_back(P);
			if ((A > 1e-9 && B < -1e-9) || (A < -1e-9 && B > 1e-9))
			{
				const double T = A / (A - B);
				Kept.push_back({ P[0] + (Q[0] - P[0]) * T, P[1] + (Q[1] - P[1]) * T });
			}
		}
		return Kept;
	}

	/** Words in block letters about a board's middle: High metres tall in all, their strokes Thick wide. */
	inline void Write(Layer& Brush, const Board& B, const std::string& Words, double High, double Thick, const Rgb& Ink, int Coats, double Broad = 0.62, double Apart = 0.30)
	{
		// (a letter's strokes run between its box's edges less half a stroke, so the whole of it is High tall and Wide wide)
		const double Wide = High * Broad, Step = Wide + High * Apart * 0.62;
		const double Sx = Wide - Thick, Sy = (High - Thick) / 1.5;
		double Left = -0.5 * (Step * static_cast<double>(Words.size()) - (Step - Wide)) + 0.5 * Thick;
		for (const char Each : Words)
		{
			for (const Line& Way : StrokesOf(Each))
			{
				std::vector<std::array<double, 2>> P;
				for (const auto& Q : Way) P.push_back({ Left + Q[0] * Sx, Q[1] * Sy - 0.5 * (High - Thick) });
				const auto Dir = [&P](size_t K)
				{
					const double X = P[K + 1][0] - P[K][0], Y = P[K + 1][1] - P[K][1], L = std::max(1e-9, std::hypot(X, Y));
					return std::array<double, 2>{ X / L, Y / L };
				};
				// (its two edges: square past its ends, mitred at its corners, no mitre longer than one and a half strokes)
				std::vector<std::array<double, 2>> Port, Starboard;
				for (size_t K = 0; K < P.size(); ++K)
				{
					const auto In = Dir(K == 0 ? 0 : K - 1), Go = Dir(K + 1 == P.size() ? K - 1 : K);
					double Nx = -(In[1] + Go[1]), Ny = In[0] + Go[0];
					const double L = std::max(1e-9, std::hypot(Nx, Ny));
					Nx /= L;
					Ny /= L;
					const double Half = 0.5 * Thick / std::max(1.0 / 3.0, Nx * -Go[1] + Ny * Go[0]);
					double Ex = 0.0, Ey = 0.0;
					if (K == 0) { Ex = -Go[0] * 0.5 * Thick; Ey = -Go[1] * 0.5 * Thick; }
					if (K + 1 == P.size()) { Ex = In[0] * 0.5 * Thick; Ey = In[1] * 0.5 * Thick; }
					Port.push_back({ P[K][0] + Ex + Nx * Half, P[K][1] + Ey + Ny * Half });
					Starboard.push_back({ P[K][0] + Ex - Nx * Half, P[K][1] + Ey - Ny * Half });
				}
				// (what a slanted stroke's end or a sharp corner would put past the letter's own box is cut off, as a stencil's
				// is: the points of an M, an N, a V or a W ran half as far again, and no letter stood in the middle of its shape)
				const double Box[4] = { Left - 0.5 * Thick, Left - 0.5 * Thick + Wide, -0.5 * High, 0.5 * High };
				for (size_t K = 0; K + 1 < P.size(); ++K)
				{
					std::vector<std::array<double, 2>> Piece{ Port[K], Starboard[K], Starboard[K + 1], Port[K + 1] };
					for (size_t Side = 0; Side < 4 && !Piece.empty(); ++Side)
					{
						// (a finger's breadth past it is left: no one sees it, and a cut is more triangles far off)
						bool bPast = false;
						for (const auto& Q : Piece) bPast = bPast || (Side % 2 == 0 ? Box[Side] - Q[Side / 2] : Q[Side / 2] - Box[Side]) > 0.02;
						if (bPast) Piece = Within(Piece, Side / 2, Box[Side], Side % 2 == 0);
					}
					if (Piece.size() > 2) Fill(Brush, B, Piece, Ink, Coats);
				}
			}
			Left += Step;
		}
	}

	/** Where her marks are, metres in her file's frame: the squares' middles are her file's own marks (tools/b17-next/game.py).
	 * On her fin all of a square stands on the flat between the round of its front edge and the rudder, which leaves it no
	 * more than a hand's breadth ahead and abaft (Brian, 23 December 2026: "the D on the tail is wrapping around the tail"). */
	constexpr double FinX = -10.63, FinSquareZ = 3.64, WingX = 0.74, WingY = 11.60;
	/** A triangle is as wide as it was painted, 80 inches, which on her fin runs onto the rudder: half its foot and its height;
	 * the middle of its foot on her fin and on her wing (whose apex points ahead); its letter's height and stroke, and how far
	 * the letter's middle stands over the foot. */
	constexpr double TriHalf = 1.0, TriTall = 1.73, TriFinX = -10.75, TriFinZ = 3.16, TriWingX = -0.25;
	constexpr double TriLetter = 0.82, TriThick = 0.165, TriRise = 0.62;
	/** One of the triangle's corners between its foot and its apex: U from -1 to 1 along it, V from 0 at the foot to 1. */
	inline std::array<double, 2> TriAt(double U, double V) { return { U * TriHalf * (1.0 - V), V * TriTall }; }

	/** The white square or triangle her group's letter stands on, from its place in her file (At a square's middle, Radius
	 * half its side), in her file's own frame, her nose at +X, as her letters are. The game's meshes run the other way (X
	 * and Y both turned): one turns her place into this frame and each point back, and never adds a length along X itself
	 * (Brian, 24 December 2026: "The C on the bomber isn't centered": the triangle's foot was moved the wrong way). */
	struct GroupShape
	{
		V3 Out, Up, Along, From;
		double Half = 0.0;
		bool bTriangle = false;

		GroupShape(const V3& At, const V3& Facing, double Radius, bool bOnTriangle) : Out(Facing.Unit({ 0.0, 1.0, 0.0 })), Half(Radius), bTriangle(bOnTriangle)
		{
			// (on a wing its top is ahead, on her fin above)
			const bool bWing = std::fabs(Out.Z) > 0.8;
			const V3 Top = bWing ? V3{ 1.0, 0.0, 0.0 } : V3{ 0.0, 0.0, 1.0 };
			Up = (Top - Out * Top.Dot(Out)).Unit({ 1.0, 0.0, 0.0 });
			Along = Up.Cross(Out);
			if (!bTriangle) From = At - Up * Half;
			else From = At + (bWing ? Up * (TriWingX - WingX) : V3{ TriFinX - FinX, 0.0, TriFinZ - FinSquareZ });
		}
		/** A point of it: U from -1 to 1 along it, V from 0 at its foot to 1 at its top. */
		V3 Point(double U, double V) const
		{
			const std::array<double, 2> P = bTriangle ? TriAt(U, V) : std::array<double, 2>{ U * Half, 2.0 * V * Half };
			return From + Along * P[0] + Up * P[1];
		}
		/** The middle of it and how far from there its corners reach, for the skin to be sought under it. */
		V3 Middle() const { return From + Up * (bTriangle ? TriTall * 0.4 : Half); }
		double Reach() const { return bTriangle ? TriTall * 0.75 : Half * 1.45; }
	};

	/** All she wears of her own, laid on her: Under is how many coats lie over her skin already (a group's colours: 1); Bend
	 * and Edge as Layer has them. */
	inline void Lay(const AirHullPack::Hull& From, const Skin& On, const Wear& W, int Under, AirHullPack::Ink& Into, double Bend = 0.0017, double Edge = AirHullPack::InkEdge)
	{
		// (cut coarser than her stars, for there is a set of it an aircraft: still less than the 2.5 mm it is lifted off her)
		Layer Brush(From, On, Into, Bend, Edge);
		const std::string Group(1, W.Group), Own(1, W.Letter);
		// (the panels first: what is written goes over them)
		struct Spot3
		{
			double X, Y, Z, Out, Up, Wide, High; // Out: 1 to starboard, -1 to port; Up: 1 the top of a wing, -1 its underside
		};
		static const Spot3 Spots[] = { { -8.75, 0.62, 0.35, 1, 0, 0.62, 0.42 }, { -8.75, -0.62, -0.05, -1, 0, 0.50, 0.55 }, { -9.6, -0.5, 0.45, -1, 0, 0.44, 0.36 }, { -10.05, 0.45, 0.2, 1, 0, 0.52, 0.34 },
			{ 0.55, 6.9, 0.4, 0, 1, 0.70, 0.62 }, { -0.55, 8.6, 0.4, 0, 1, 0.48, 0.80 }, { 0.75, -7.3, 0.4, 0, 1, 0.55, 0.90 }, { -0.35, -8.9, 0.4, 0, 1, 0.62, 0.50 }, { 0.25, 3.9, 0.3, 0, 1, 0.52, 0.66 }, { 0.30, -3.8, 0.3, 0, 1, 0.75, 0.48 },
			{ -9.7, 3.1, 0.9, 0, 1, 0.42, 0.62 }, { -9.6, -2.6, 0.9, 0, 1, 0.50, 0.50 }, { -9.95, 0.1, 2.05, 1, 0, 0.46, 0.34 }, { -9.75, -0.1, 2.15, -1, 0, 0.38, 0.44 } };
		constexpr uint32_t ManySpots = sizeof(Spots) / sizeof(Spots[0]);
		// (one or two, in her own olive, seldom in primer: more of them, or bare metal, and she looks put together from others)
		const uint32_t Panels = 1 + static_cast<uint32_t>(Share(W.Seed, 3) * 2.0), First = static_cast<uint32_t>(Share(W.Seed, 4) * ManySpots);
		for (uint32_t K = 0; K < Panels; ++K)
		{
			const Spot3& Q = Spots[(First + K * 5) % ManySpots]; // (five and fourteen share no factor: no place twice)
			const V3 Face = Q.Up != 0.0 ? V3{ 0.0, 0.0, Q.Up } : V3{ 0.0, Q.Out, 0.0 };
			Skin::Place Here;
			if (!On.On({ Q.X, Q.Y, Q.Z }, Face, 1.0, Here)) continue;
			Board B;
			B.At = Here.At;
			B.Out = Here.Out;
			B.Right = (V3{ 1.0, 0.0, 0.0 } - Here.Out * Here.Out.X).Unit({ 1.0, 0.0, 0.0 });
			B.Up = Here.Out.Cross(B.Right);
			const double Size = 0.75 + 0.5 * Share(W.Seed, 10 + K), Kind = Share(W.Seed, 30 + K);
			const double A = 0.5 * Q.Wide * Size, H = 0.5 * Q.High * Size;
			Fill(Brush, B, { { -A, -H }, { A, -H }, { A, H }, { -A, H } }, Kind < 0.85 ? Olive : Primer, Under);
		}
		for (const double Hand : { 1.0, -1.0 })
		{
			const double X = W.bTriangle ? TriFinX : FinX;
			if (W.bTriangle) Write(Brush, Side(X, TriFinZ + TriRise, Hand, 0.08), Group, TriLetter, TriThick, Dark, Under + 1, 0.72);
			else Write(Brush, Side(X, FinSquareZ, Hand, 0.08), Group, 0.74, 0.147, Dark, Under + 1, 0.72);
			Write(Brush, Side(X, 2.93, Hand, 0.10), W.Serial, 0.27, 0.047, Yellow, Under);
			Write(Brush, Side(X, 2.40, Hand, 0.12), Own, 0.58, 0.10, Yellow, Under);
			// (abaft her waist window: her squadron's two, a space, her own)
			Write(Brush, Side(-7.24, 0.06, Hand, 0.82), W.Squadron + " " + Own, 0.68, 0.108, Grey, Under);
		}
		if (W.bTriangle) Write(Brush, Top(TriWingX + TriRise, WingY, 0.60), Group, TriLetter, TriThick, Dark, Under + 1, 0.72);
		else Write(Brush, Top(WingX, WingY, 0.60), Group, 1.20, 0.24, Dark, Under + 1, 0.72);
		// (her raids, a small bomb each by her nose, ten a row, the first row at the top)
		for (int K = 0; K < W.Raids; ++K)
		{
			const double X = 3.42 + 0.31 - 0.069 * (K % 10), Z = 0.66 - 0.115 * (K / 10);
			const Board B = Side(X, Z, -1.0, 1.05);
			Fill(Brush, B, { { 0.0, -0.043 }, { 0.013, -0.026 }, { 0.013, 0.012 }, { 0.004, 0.026 }, { 0.013, 0.042 }, { -0.013, 0.042 }, { -0.004, 0.026 }, { -0.013, 0.012 }, { -0.013, -0.026 } }, Yellow, Under);
		}
	}
}
