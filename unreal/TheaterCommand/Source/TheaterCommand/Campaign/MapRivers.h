#pragma once

#include <algorithm>
#include <cmath>

#include "Campaign/MapWoods.h"

/**
 * (Release 2, tc.Map.TrueRivers; Brian, 24 December 2026, of all the game's graphics: "Make it look great".) EUROPE'S
 * RIVERS AS RIVERS LIE. On the Mac's pictures a river was a ribbon of one breadth and one blue with a ruled dark line down
 * either side, a road painted blue. Here are its sums, plain numbers without Unreal (Tools/true_land checks them):
 *   it swells and narrows along its way, its banks are ragged, and its deep channel wanders from side to side;
 *   the water is lighter midstream than under its banks, and lighter and darker by reaches;
 *   pale sand lies on the inside of a bend, here and there;
 *   the ground along it is damp and dark, thinning out into the fields.
 * It stays blue: the art director's ruling, that a grey or a brown ribbon reads as a road.
 */
namespace TheaterMapRivers
{
	using TheaterMapWoods::Ease;
	using TheaterMapWoods::Rolling;

	/** How far along the river, in map units, from one cross-section to the next. */
	constexpr double Step = 1.0;
	/** How far before and behind a place its bend is measured, in steps. */
	constexpr int Bend = 5;

	/** How broad the river is here against its plain breadth: 0.5 to 1.5, by its own reaches. */
	inline double Swell(double Run, int River) { return 1.0 + 0.32 * Rolling(Run, River * 31.0, 9.0, 5u) + 0.18 * Rolling(Run, River * 31.0, 3.7, 6u); }

	/** One cross-section: its five points and the damp ground's four, as distances to the left of the way it runs, and their paints as light. */
	struct FSection
	{
		double Across[5] = {}; // the left edge, the water by it, midstream, the water by the right edge, the right edge
		double Damp[4] = {};   // the outer and the inner rim of the damp ground on the left, the inner and the outer on the right
		float Midstream[3] = {}, Beside[3] = {}, Left[3] = {}, Right[3] = {};
	};
	/** What may be tried otherwise (TrueLand::FNumbers has the same). */
	struct FPaint
	{
		float Water[3] = { 0.032f, 0.068f, 0.092f };
		float Sides = 0.62f, Sand = 1.0f;
		double DampWide = 0.85;
	};
	/**
	 * The section `Run` map units down river number `River`, where it is `Half` broad to either side (its swelling already
	 * in it) and `Thin` of a grown river (0 to 1: at its spring its banks are a thread like itself). `SideX, SideY` is
	 * the way to its left, `Turn` how sharply it bends there (under 0 to the left, over 0 to the right).
	 */
	inline FSection At(double Run, int River, double Half, double Thin, double SideX, double SideY, double Turn, const FPaint& Paint)
	{
		FSection Out;
		const double R = River;
		const double RagLeft = 0.17 * Thin * Rolling(Run, 1.0 + R * 7.0, 1.9, 7u), RagRight = 0.17 * Thin * Rolling(Run, 2.0 + R * 7.0, 1.9, 8u);
		const double Sand = Paint.Sand * Ease(0.02, 0.11, std::fabs(Turn)) * Ease(-0.30, 0.20, Rolling(Run, R * 17.0, 6.5, 12u));
		const double SandLeft = Turn < 0.0 ? Sand : 0.0, SandRight = Turn > 0.0 ? Sand : 0.0;
		const double In = std::min(std::max(0.12, Half * 0.36), Half * 0.8);
		Out.Across[0] = Half + 0.05 * Thin + RagLeft + 0.30 * Thin * SandLeft; // (a bar of sand runs out from the bank, and in under the shallows)
		Out.Across[1] = Half - In + RagLeft * 0.5 - 0.34 * Half * SandLeft;
		Out.Across[2] = 0.30 * Half * Rolling(Run, R * 3.0, 7.0, 9u);
		Out.Across[3] = -(Half - In) - RagRight * 0.5 + 0.34 * Half * SandRight;
		Out.Across[4] = -Half - 0.05 * Thin - RagRight - 0.30 * Thin * SandRight;
		// (never one across the other, however narrow it runs)
		Out.Across[1] = std::min(Out.Across[1], Out.Across[0] - 0.02);
		Out.Across[3] = std::max(Out.Across[3], Out.Across[4] + 0.02);
		Out.Across[2] = std::min(std::max(Out.Across[2], Out.Across[3] + 0.01), std::max(Out.Across[1] - 0.01, Out.Across[3] + 0.01));

		const double Wide = Paint.DampWide * (0.35 + 0.65 * Thin);
		Out.Damp[0] = Out.Across[0] + Wide * (1.0 + 0.5 * Rolling(Run, R * 5.0, 2.3, 13u));
		Out.Damp[1] = Out.Across[0] - 0.05 * Thin;
		Out.Damp[2] = Out.Across[4] + 0.05 * Thin;
		Out.Damp[3] = Out.Across[4] - Wide * (1.0 + 0.5 * Rolling(Run, R * 5.0 + 50.0, 2.3, 14u));

		const float Light = static_cast<float>(1.0 + 0.26 * Rolling(Run, R * 11.0, 5.0, 10u) + 0.12 * Rolling(Run, R * 11.0, 1.6, 11u));
		const float ToNorthWest = static_cast<float>((-SideX - SideY) * 0.7071); // (the bank that looks to the north-west lies in its own shade)
		// (the river's own material takes most of the red out by day, 0.42, 0.62, 0.78 of each: the sand has it put back)
		const float Earth[3] = { 0.0125f, 0.0175f, 0.0165f }, Pale[3] = { 0.215f, 0.140f, 0.082f };
		for (int K = 0; K < 3; ++K)
		{
			Out.Midstream[K] = Paint.Water[K] * Light;
			Out.Beside[K] = Paint.Water[K] * Paint.Sides * (0.5f + 0.5f * Light);
			const float L = Earth[K] * (1.0f - 0.4f * ToNorthWest), Rt = Earth[K] * (1.0f + 0.4f * ToNorthWest);
			Out.Left[K] = L + (Pale[K] - L) * static_cast<float>(SandLeft);
			Out.Right[K] = Rt + (Pale[K] - Rt) * static_cast<float>(SandRight);
		}
		return Out;
	}
}
