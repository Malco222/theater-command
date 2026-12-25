#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "Campaign/MapCrowns.h"

/**
 * (Release 2, tc.Map.TrueWoods; Brian, 24 December 2026, of all the game's graphics: "Make it look great", "Make this the
 * new go forward standard on all graphics".) WHERE THE CAMPAIGN MAP'S TREES STAND, and the shade they throw. On the Mac's
 * pictures of that morning a wood was a scatter of bright green beads on a flat green patch, evenly apart, with no shade
 * under it. Here are the sums, plain numbers without Unreal, so that Tools/true_land can count and check them (what a
 * tree looks like is MapCrowns.h's):
 *   trees gather in stands with glades between them, where a wood was as even as a planted orchard;
 *   a tree at a wood's edge or by itself lies on a ragged patch of its own shade, thrown away from the lamp; inside a wood
 *   the whole floor is dark;
 *   small copses stand in the farmland, and alder and willow in clumps along the rivers.
 */
namespace TheaterMapWoods
{
	struct FTone { float R = 0, G = 0, B = 0; };
	inline FTone Mix(const FTone& A, const FTone& B, float T) { return FTone{ A.R + (B.R - A.R) * T, A.G + (B.G - A.G) * T, A.B + (B.B - A.B) * T }; }
	inline FTone Times(const FTone& A, float By) { return FTone{ A.R * By, A.G * By, A.B * By }; }

	/** A throw between 0 and 1 of a place's own, the same every time. */
	inline float Throw(uint32_t A, uint32_t B)
	{
		uint32_t H = A * 0x9E3779B1u ^ (B + 0x7F4A7C15u) * 0x85EBCA77u;
		H ^= H >> 15; H *= 0x2C1B3C6Du; H ^= H >> 12; H *= 0x297A2D39u; H ^= H >> 15;
		return static_cast<float>(H & 0xFFFFFF) / 16777216.0f;
	}
	inline double Ease(double A, double B, double X) { const double T = X <= A ? 0.0 : X >= B ? 1.0 : (X - A) / (B - A); return T * T * (3.0 - 2.0 * T); }

	/** A soft unevenness over the land, about -1 to 1: `Wide` map units from one rise to the next. */
	inline double Rolling(double X, double Y, double Wide, uint32_t Seed)
	{
		X /= Wide; Y /= Wide;
		const double FX = std::floor(X), FY = std::floor(Y);
		const double U = Ease(0.0, 1.0, X - FX), V = Ease(0.0, 1.0, Y - FY);
		auto At = [&](int I, int J) { return Throw(static_cast<uint32_t>(static_cast<int64_t>(FX) + I + 100000) * 7919u + Seed, static_cast<uint32_t>(static_cast<int64_t>(FY) + J + 100000)); };
		const double Top = At(0, 0) + (At(1, 0) - At(0, 0)) * U, Low = At(0, 1) + (At(1, 1) - At(0, 1)) * U;
		return 2.0 * (Top + (Low - Top) * V) - 1.0;
	}

	/** How thickly trees stand at a place the paint calls so wooded (0 to 1): close in the stands, few in the glades. */
	inline double Stand(double X, double Y, double Wooded)
	{
		if (Wooded < 0.24) { return 0.0; }
		if (Wooded >= 0.88) { return 1.0; } // (no glade is deep enough there)
		const double Glade = 0.62 * Rolling(X, Y, 11.0, 17u) + 0.38 * Rolling(X, Y, 4.7, 29u);
		return Ease(0.36, 0.58, Wooded + 0.3 * Glade);
	}

	/** The places where a tree may stand: one to every so many map units each way, each a little off its place. */
	constexpr double Spacing = 1.3;
	/** One such place and its dice, which are its own: the same whichever square of country is planted, and in every month. */
	struct FPlace
	{
		double X = 0, Y = 0;
		uint32_t Seed = 1;
		double Chance = 0; // a tree stands here if the wood is at least so thick
		double Size = 1, Light = 1;
		float Own = 0;     // which of them turn first in the autumn, and are first bare
		float Kind = 0;    // a fir below the place's share of firs
	};
	inline FPlace PlaceAt(int I, int J)
	{
		FPlace At;
		const uint32_t S = static_cast<uint32_t>(I + 5000) * 73856093u ^ static_cast<uint32_t>(J + 5000) * 19349663u;
		At.Seed = S;
		At.X = (I + static_cast<double>(Throw(S, 1u))) * Spacing;
		At.Y = (J + static_cast<double>(Throw(S, 2u))) * Spacing;
		At.Chance = Throw(S, 3u);
		At.Size = 0.75 + 0.5 * Throw(S, 4u);
		At.Light = 0.8 + 0.35 * Throw(S, 5u);
		At.Own = Throw(S, 6u);
		At.Kind = Throw(S, 7u);
		return At;
	}
	/** Of the trees at a place, how many are firs: more to the north (small y) and on high ground. */
	inline double Firs(double Y, double Height) { return std::min(0.92, std::max(0.05, 0.15 + (700.0 - Y) / 600.0 + Height * 0.35)); }
	constexpr double Close = 0.93; // how much of a stand's places have their tree
	/** How likely a place in the farmland is to have a tree: in small copses, and here and there one alone. `Farm` is how much of the ground is farmed. */
	inline double Copse(double X, double Y, double Farm) { return (Ease(0.62, 0.8, Rolling(X, Y, 5.5, 71u)) * 0.75 + 0.006) * Farm; }
	/** And how likely a step of a river's bank is, `Run` map units down river number `River`, on one side (-1 or 1). */
	inline double Bank(double Run, int Side, int River) { return Ease(-0.1, 0.5, Rolling(Run + Side * 400 + River * 977, 3.0, 7.0, 91u)) * 0.85; }
	/** How dark the floor of the woods lies, 0 to 1. */
	inline double Floor(double Standing) { return Ease(0.15, 0.85, Standing); }

	/** What a tree is and what colour, in one of the year's seven looks (0 summer, 1 September, 2 October, 3 November, 4 winter, 5 March, 6 April). */
	struct FDress
	{
		TheaterMapCrowns::EKind Kind = TheaterMapCrowns::EKind::Leafy;
		FTone Leaf;        // (linear, before the lamp)
		double Tall = 1.0; // its height on the map, for a tree of size 1, in map units
	};
	inline FDress Dress(const FPlace& At, double FirShare, int Look)
	{
		using TheaterMapCrowns::EKind;
		// (Each leaf is dark between its neighbours' shade, which the sheet holds: the paint is so much lighter than a wood is seen.)
		const float L = 2.6f * static_cast<float>(At.Light);
		if (At.Kind < FirShare) { return FDress{ EKind::Fir, Times(FTone{ 0.016f, 0.028f, 0.017f }, L), 2.25 }; }
		const FTone Summer = Mix(FTone{ 0.031f, 0.050f, 0.017f }, FTone{ 0.043f, 0.052f, 0.018f }, Throw(At.Seed, 5u));
		const FTone Fresh{ 0.040f, 0.062f, 0.018f }, Gold{ 0.064f, 0.052f, 0.018f }, Rust{ 0.050f, 0.035f, 0.016f }, Twigs{ 0.050f, 0.040f, 0.030f };
		FTone Leaf = Summer;
		bool bBare = false;
		switch (Look)
		{
		case 1: Leaf = At.Own < 0.07f ? Gold : At.Own < 0.12f ? Rust : Summer; break;
		case 2: Leaf = At.Own < 0.14f ? Gold : At.Own < 0.36f ? Rust : Summer; break;
		case 3: bBare = At.Own < 0.35f; Leaf = At.Own < 0.6f ? Rust : Summer; break;
		case 4: bBare = true; break;
		case 5: bBare = At.Own < 0.55f; Leaf = Fresh; break;
		case 6: Leaf = Fresh; break;
		default: break;
		}
		return bBare ? FDress{ EKind::Bare, Times(Twigs, L), 1.75 } : FDress{ EKind::Leafy, Times(Leaf, L), 1.5 };
	}
	/**
	 * How much of the snow that lies at a place one tree there carries, 0 to 1. On the Mac's pictures of the night of 25
	 * December every tree was white over: a leafless one, all twigs, read as a scrap of white paper lying on the field, and
	 * a wood of them as torn paper. Snow stays on a fir's boughs, on one more than on the next; a bare tree carries a line
	 * of it here and there and stays dark.
	 */
	inline float Carries(TheaterMapCrowns::EKind Kind, uint32_t Seed)
	{
		const float T = Throw(Seed, 8u);
		return Kind == TheaterMapCrowns::EKind::Bare ? 0.25f * T : 0.12f + 0.58f * T;
	}
	/** And how light bare twigs are where so much snow lies round them (0 to 1): wet and dark against it. */
	inline float Wet(double Lying) { return 1.0f - 0.45f * static_cast<float>(Lying); }
	/** Which of the sheet's pictures of its kind a tree is. */
	inline int CellOf(TheaterMapCrowns::EKind Kind, uint32_t Seed)
	{
		return Kind == TheaterMapCrowns::EKind::Leafy ? static_cast<int>((Seed >> 9) % 8u) : (Kind == TheaterMapCrowns::EKind::Fir ? 8 : 12) + static_cast<int>((Seed >> 9) % 4u);
	}
	/** A colour's share (0 to 1) as the mesh keeps it, a byte, which the material raises to the power of 2.2 again. */
	inline uint8_t Kept(float Light) { return static_cast<uint8_t>(std::min(255.0f, 255.0f * std::pow(std::max(0.0f, Light), 1.0f / 2.2f) + 0.5f)); }

	/** A tree as its shade knows it: its foot, its height and its half breadth, all in the world's measure. */
	struct FTree
	{
		double X = 0, Y = 0;
		double High = 1, Wide = 0.5;
		uint32_t Seed = 1;
	};
	/** (a fir's shade is tall and narrow; the numbers are of a tree of size 1, in map units) */
	inline FTree ShadeOf(TheaterMapCrowns::EKind Kind, double Size, uint32_t Seed)
	{
		const bool bLeafy = Kind == TheaterMapCrowns::EKind::Leafy;
		return FTree{ 0.0, 0.0, Size * (Kind == TheaterMapCrowns::EKind::Fir ? 2.2 : bLeafy ? 1.55 : 1.5), Size * (bLeafy ? 0.82 : 0.62), Seed };
	}

	/** The shade a tree stands on: a ragged patch lying on the ground, thrown away from the lamp, dark at the foot and thin at its rim. `Lay(x, y, k)` gives a point on the ground (world's measure), `k` how dark (1 at the foot, 0 at the rim). */
	template <class TLay, class TFace>
	void Shade(const FTree& Tree, double AwayX, double AwayY, double Long, TLay&& Lay, TFace&& Face)
	{
		constexpr int Sides = 6;
		int Points[Sides];
		const double Reach = Long * Tree.High;
		const int Foot = Lay(Tree.X + 0.35 * AwayX * Reach, Tree.Y + 0.35 * AwayY * Reach, 1.0);
		for (int K = 0; K < Sides; ++K)
		{
			const double Angle = 6.2831853 * K / Sides + 0.4;
			const double C = std::cos(Angle), S = std::sin(Angle), Along = C * AwayX + S * AwayY;
			const double Far = Tree.Wide * (1.25 + 0.7 * (Throw(Tree.Seed, 300u + static_cast<uint32_t>(K)) - 0.5));
			const double Thrown = Along > 0.0 ? Reach * (0.5 + 0.5 * Along) : 0.0;
			Points[K] = Lay(Tree.X + C * Far + AwayX * Thrown, Tree.Y + S * Far + AwayY * Thrown, 0.0);
		}
		for (int K = 0; K < Sides; ++K) { Face(Foot, Points[K], Points[(K + 1) % Sides]); }
	}
}
