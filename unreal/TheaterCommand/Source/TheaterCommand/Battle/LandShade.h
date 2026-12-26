// Theater Command - the ground battle's footprint shade (release 2; the art director on cut 4, fix 3).
//
// Under a tank's belly the ground sees almost none of the sky and none of the bounce off the lit field, so it is dark
// whatever the sun does; out past her tracks it comes back to the open ground's light within a metre or so. The sun's
// shadow gives only part of that, and on the side toward the sun none of it, so a tank stood on the field "as on a
// mat". This lays that shade as a flat mesh over the ground (model axes, as her root stands), the share of the light
// left at each point in its colour, which the scene draws multiplying what is behind it (M_LandShade, build_content.py):
// deepest under the belly, a little lighter at the outline, back to nothing over about a metre outside, the outer edge
// wavering so that no straight line shows. The same for a gun (lighter), a lorry, a standing man (a small round blob)
// and a prone one (his body's length).
//
// No engine in here: Tools/land_field's test builds it with the ground and checks it.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace LandShade
{
	/** What is laid: an outline on the ground (a rounded box, model axes x forward, y right, metres from the root) and
	 * the shade's shares of light, as the eye would measure them (the material makes them linear). */
	struct Shape
	{
		double LoX = -3.0, LoY = -1.6, HiX = 3.0, HiY = 1.6;
		/** The outline's corners' radius (no more than half the box's shorter side). */
		double Corner = 0.6;
		/** How far inside the outline the shade comes to its deepest (no more than the corner's radius). */
		double Deep = 0.6;
		/** The share of light left at its deepest, at the outline, and (always) 1 at its outer edge. */
		double Belly = 0.35, Edge = 0.5;
		/** How far outside the outline it is back to none: varied by up to Wander of it along the outline. */
		double Feather = 1.0, Wander = 0.2;
		/** How high over the ground (model z 0) it is laid. */
		double Lift = 0.06;
		/** The outline's pieces: no straight piece longer than Step, Arc pieces a corner. */
		double Step = 0.7;
		int Arc = 5;
		/** Laid as a ring alone: nothing further inside the outline than Deep (FromAbove). */
		bool bRing = false;
		/** For the outer edge's waver. */
		uint32_t Seed = 1;
	};

	/** The shade laid: points (x, y, z a point, model axes, metres), the share of light left at each (0 to 1), and
	 * triangles (three points' numbers each). Every triangle turns the same way seen from above, none overlapping. */
	struct Mesh
	{
		std::vector<float> Points;
		std::vector<float> Light;
		std::vector<uint32_t> Triangles;

		size_t Count() const { return Light.size(); }
		void Clear()
		{
			Points.clear();
			Light.clear();
			Triangles.clear();
		}
	};

	inline double Smooth(double T)
	{
		T = std::clamp(T, 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	/** The outline's sizes as laid: the box's half sides, the corner's radius and the depth, kept sensible. */
	struct Fitted
	{
		double CX = 0.0, CY = 0.0, AX = 0.0, AY = 0.0, R = 0.0, Deep = 0.0;
	};

	inline Fitted Fit(const Shape& S)
	{
		Fitted F;
		F.CX = 0.5 * (S.LoX + S.HiX);
		F.CY = 0.5 * (S.LoY + S.HiY);
		const double HX = std::max(0.01, 0.5 * std::fabs(S.HiX - S.LoX)), HY = std::max(0.01, 0.5 * std::fabs(S.HiY - S.LoY));
		F.R = std::clamp(S.Corner, 0.005, std::min(HX, HY));
		F.AX = HX - F.R;
		F.AY = HY - F.R;
		F.Deep = std::clamp(S.Deep, 0.0, F.R);
		return F;
	}

	/** How far a point (model x, y) is outside the outline (under 0: inside). */
	inline double Outside(const Fitted& F, double X, double Y)
	{
		const double QX = std::fabs(X - F.CX) - F.AX, QY = std::fabs(Y - F.CY) - F.AY;
		return std::hypot(std::max(QX, 0.0), std::max(QY, 0.0)) + std::min(std::max(QX, QY), 0.0) - F.R;
	}

	/** The share of light left at D outside the outline (under 0: inside), with the feather there F. */
	inline double LightAt(const Shape& S, double Deep, double D, double Feather)
	{
		if (D <= 0.0)
		{
			return Deep > 1e-9 ? S.Belly + (S.Edge - S.Belly) * Smooth((D + Deep) / Deep) : S.Edge;
		}
		return S.Edge + (1.0 - S.Edge) * Smooth(D / std::max(1e-6, Feather));
	}

	/**
	 * Lays the shade (Out emptied first). Rings round the outline's core (the box less its corners' radius): four
	 * inside, from Deep in to the outline, and five outside to the feather's edge, its distance wavering along the
	 * outline (two waves round it, from the seed); the core filled from its middle at the deepest share, or left open
	 * where only a ring is asked for.
	 */
	inline void Make(const Shape& S, Mesh& Out)
	{
		Out.Clear();
		const Fitted F = Fit(S);
		// The ring's places round the core: each a point on the core's edge and the way out from it, with its distance
		// along the outline (for the waver). Corners counter-clockwise from the front right, each its arc (its last
		// point left to the side after it), then the side to the next corner.
		struct Way
		{
			double X, Y, NX, NY, Along;
		};
		std::vector<Way> Ring;
		const double Pi = 3.14159265358979323846;
		const double CornerX[4] = { F.AX, -F.AX, -F.AX, F.AX }, CornerY[4] = { F.AY, F.AY, -F.AY, -F.AY };
		const int Arc = std::max(1, S.Arc);
		double Along = 0.0;
		for (int K = 0; K < 4; ++K)
		{
			const double From = K * 0.5 * Pi;
			for (int I = 0; I < Arc; ++I)
			{
				const double A = From + 0.5 * Pi * I / Arc;
				Ring.push_back({ F.CX + CornerX[K], F.CY + CornerY[K], std::cos(A), std::sin(A), Along });
				Along += F.R * 0.5 * Pi / Arc;
			}
			const int Next = (K + 1) % 4;
			const double SX = CornerX[Next] - CornerX[K], SY = CornerY[Next] - CornerY[K];
			const double Long = std::hypot(SX, SY);
			if (Long < 1e-9)
			{
				continue;
			}
			const double A = From + 0.5 * Pi;
			const int Pieces = std::max(1, static_cast<int>(std::ceil(Long / std::max(0.05, S.Step))));
			for (int M = 0; M < Pieces; ++M)
			{
				const double T = static_cast<double>(M) / Pieces;
				Ring.push_back({ F.CX + CornerX[K] + SX * T, F.CY + CornerY[K] + SY * T, std::cos(A), std::sin(A), Along });
				Along += Long / Pieces;
			}
		}
		const double Round = std::max(1e-6, Along);
		// The waver: two waves round the outline, about 3 m and 1.6 m long, their phases from the seed.
		uint32_t Rng = S.Seed * 2654435761u + 0x9e3779b9u;
		auto Rand = [&Rng]() { Rng = Rng * 1664525u + 1013904223u; return (Rng >> 8) / 16777216.0; };
		const double P1 = 2.0 * Pi * Rand(), P2 = 2.0 * Pi * Rand();
		const double N1 = std::max(1.0, std::round(Round / 3.0)), N2 = std::max(2.0, std::round(Round / 1.6));
		auto FeatherAt = [&](double At) {
			const double W = 0.6 * std::sin(2.0 * Pi * N1 * At / Round + P1) + 0.4 * std::sin(2.0 * Pi * N2 * At / Round + P2);
			return std::max(0.05, S.Feather * (1.0 + S.Wander * W));
		};
		// The rings, inside out: four from Deep in to the outline, five out to the feather's edge.
		const double Inside[4] = { 0.0, 1.0 / 3.0, 2.0 / 3.0, 1.0 };
		const double Outward[5] = { 0.12, 0.3, 0.5, 0.72, 1.0 };
		const int Rings = 9;
		const size_t N = Ring.size();
		Out.Points.reserve((N * Rings + 1) * 3);
		Out.Light.reserve(N * Rings + 1);
		auto Put = [&Out, &S](double X, double Y, double Light) {
			Out.Points.push_back(static_cast<float>(X));
			Out.Points.push_back(static_cast<float>(Y));
			Out.Points.push_back(static_cast<float>(S.Lift));
			Out.Light.push_back(static_cast<float>(std::clamp(Light, 0.0, 1.0)));
		};
		// (the core's middle, at the deepest share)
		if (!S.bRing)
		{
			Put(F.CX, F.CY, S.Belly);
		}
		for (int J = 0; J < Rings; ++J)
		{
			for (const Way& W : Ring)
			{
				// (how far outside the outline this ring is here)
				const double Feather = FeatherAt(W.Along);
				const double Off = J < 4 ? -F.Deep * (1.0 - Inside[J]) : Outward[J - 4] * Feather;
				const double Reach = F.R + Off;
				Put(W.X + W.NX * Reach, W.Y + W.NY * Reach, J == Rings - 1 ? 1.0 : LightAt(S, F.Deep, Off, Feather));
			}
		}
		// The core's fill: a fan from its middle to the first ring (the core's edge pushed out by R - Deep, convex).
		const uint32_t First = S.bRing ? 0u : 1u;
		for (size_t K = 0; K < N && !S.bRing; ++K)
		{
			const uint32_t A = First + static_cast<uint32_t>(K), B = First + static_cast<uint32_t>((K + 1) % N);
			Out.Triangles.insert(Out.Triangles.end(), { 0u, A, B });
		}
		// Each ring to the next.
		for (int J = 0; J + 1 < Rings; ++J)
		{
			const uint32_t In = First + static_cast<uint32_t>(J * N), Outer = First + static_cast<uint32_t>((J + 1) * N);
			for (size_t K = 0; K < N; ++K)
			{
				const uint32_t K0 = static_cast<uint32_t>(K), K1 = static_cast<uint32_t>((K + 1) % N);
				Out.Triangles.insert(Out.Triangles.end(), { In + K0, Outer + K0, Outer + K1 });
				Out.Triangles.insert(Out.Triangles.end(), { In + K0, Outer + K1, In + K1 });
			}
		}
	}

	/** The shapes the battle lays. Box: the thing's outline on the ground (model axes). */
	inline Shape Tank(double LoX, double LoY, double HiX, double HiY)
	{
		Shape S;
		S.LoX = LoX;
		S.LoY = LoY;
		S.HiX = HiX;
		S.HiY = HiY;
		return S;
	}

	/** A lorry: more sky under her (high on her wheels), lighter. */
	inline Shape Lorry(double LoX, double LoY, double HiX, double HiY)
	{
		Shape S = Tank(LoX, LoY, HiX, HiY);
		S.Belly = 0.45;
		S.Edge = 0.6;
		S.Feather = 0.9;
		return S;
	}

	/** A car, a jeep or an armoured car: high on her wheels, so lighter than a lorry, and soft to nothing a tenth of
	 * her length past her outline (0.25 to 0.45 m), so that the whole shade is no longer than about 1.2 of her (the art
	 * director's Mac pass 1, B4: a tank's shade under a jeep read as a near-black patch about twice her size). */
	inline Shape Car(double LoX, double LoY, double HiX, double HiY)
	{
		Shape S = Tank(LoX, LoY, HiX, HiY);
		const double Long = std::fabs(HiX - LoX), Wide = std::fabs(HiY - LoY);
		S.Corner = std::clamp(0.25 * std::min(Long, Wide), 0.1, 0.45);
		S.Deep = S.Corner;
		S.Belly = 0.55;
		S.Edge = 0.7;
		S.Feather = std::clamp(0.1 * Long, 0.25, 0.45);
		S.Wander = 0.1;
		return S;
	}

	/** The same shade as the general sees it from above (with the row "armourskin"; the Mac's pictures of 23 December: "the
	 * dark smudge under every tank and vehicle is too strong"): as deep under the belly, where only a low eye looks, but
	 * half as dark at the outline and gone in two thirds of the way, so no dark rim stands round her on the field. */
	inline Shape Softer(const Shape& Laid)
	{
		Shape S = Laid;
		S.Edge = 1.0 - 0.5 * (1.0 - Laid.Edge);
		S.Feather = Laid.Feather * 2.0 / 3.0;
		return S;
	}

	/**
	 * The shade in the general's view (with the row "armourskin"). His view used to lay her whole shade 1.4 times as big:
	 * its dark middle, a tenth of the light, came out a metre and more round her as a smudge, and the Mac drew it over her
	 * own hull too, all but her highest parts (24 December: the same two half-tracks black with it and pale without), so
	 * tanks stood near-black on the field. So from above only what shows of it is laid: a ring, darkest at her outline,
	 * soft to nothing outside her and half a metre in under her, and nothing further in, where her hull hides the ground;
	 * drawn over her by mistake it cannot blacken her. A gun is open and the ground shows through her (bOpen): hers is
	 * whole, and faint.
	 */
	inline Shape FromAbove(const Shape& Laid, bool bOpen)
	{
		Shape S = Laid;
		S.Edge = 1.0 - 0.76 * (1.0 - Laid.Edge);
		S.Feather = 0.9 * Laid.Feather;
		if (bOpen)
		{
			S.Belly = std::max(0.8, Laid.Belly);
			S.Edge = std::max(0.86, S.Edge);
			return S;
		}
		S.bRing = true;
		S.Belly = 1.0;
		S.Deep = 0.85 * Laid.Deep;
		return S;
	}

	/** The shade's strength where snow lies (0 none to 1 the whole field): the snow throws the sun back up under a
	 * vehicle, so less of it is lost there; at full snow 0.6 of the shade, which keeps a tank's belly over L 100 on
	 * snow at L 158 (the material lays it as 1 - Strength x (1 - the share, linear)). */
	inline double SnowStrength(double SnowLying)
	{
		return 1.0 - 0.4 * std::clamp(SnowLying, 0.0, 1.0);
	}

	/** A gun: its shield, wheels and trails, about 0.6 at most. */
	inline Shape Gun(double LoX, double LoY, double HiX, double HiY)
	{
		Shape S = Tank(LoX, LoY, HiX, HiY);
		S.Corner = 0.4;
		S.Deep = 0.4;
		S.Belly = 0.6;
		S.Edge = 0.7;
		S.Feather = 0.6;
		return S;
	}

	/** A standing man: a round blob 0.6 m across at 0.7, soft to nothing 0.3 m beyond. */
	inline Shape Standing()
	{
		Shape S;
		S.LoX = -0.3;
		S.LoY = -0.3;
		S.HiX = 0.3;
		S.HiY = 0.3;
		S.Corner = 0.3;
		S.Deep = 0.3;
		S.Belly = 0.7;
		S.Edge = 0.82;
		S.Feather = 0.3;
		S.Wander = 0.1;
		S.Lift = 0.03;
		S.Arc = 3;
		return S;
	}

	/** A prone man: his body's shape, 1.8 m by 0.5, at 0.75 (his head toward x, his root at his hips). */
	inline Shape Prone()
	{
		Shape S;
		S.LoX = -0.95;
		S.LoY = -0.25;
		S.HiX = 0.85;
		S.HiY = 0.25;
		S.Corner = 0.25;
		S.Deep = 0.2;
		S.Belly = 0.75;
		S.Edge = 0.85;
		S.Feather = 0.25;
		S.Wander = 0.1;
		S.Lift = 0.03;
		S.Arc = 3;
		return S;
	}

	/** A man's shadow in the sun as the general sees it from above (the row "longshadows"), CastLong metres from his feet
	 * (the root) along x and 0.44 m wide at the shoulders' height, made longer or shorter by the instance's own x: a man is
	 * four or five of the picture's points from 250 m, but his shadow is as long as the sun is low, and in a picture from
	 * the air it is the shadows that are seen first. Light: the share of the open ground's light left in it, as the eye
	 * measures it (Sunlit's). Laid higher than his own footprint, since the far tiles' ground lies a few centimetres off
	 * the ground he stands on. */
	inline constexpr double CastLong = 3.0;
	inline Shape Cast(double Light)
	{
		Shape S;
		S.LoX = -0.12;
		S.LoY = -0.22;
		S.HiX = CastLong;
		S.HiY = 0.22;
		S.Corner = 0.2;
		S.Deep = 0.14;
		S.Belly = std::clamp(Light, 0.0, 1.0);
		S.Edge = S.Belly + 0.3 * (1.0 - S.Belly);
		S.Feather = 0.16;
		S.Wander = 0.0;
		S.Lift = 0.12;
		// (as few pieces as still read as one from 80 m and more: there are as many of these as men in the picture)
		S.Step = CastLong;
		S.Arc = 1;
		return S;
	}

	/** What the eye measures of the open ground's light in a cast shadow, for Cast: Shade the share left there (linear, the
	 * day's), Overcast 0 to 1 (under a closed sky nothing throws a shadow of its own: 1, none). */
	inline double Sunlit(double Shade, double Overcast)
	{
		return 1.0 - (1.0 - std::pow(std::clamp(Shade, 0.0, 1.0), 1.0 / 2.2)) * std::clamp(1.0 - Overcast, 0.0, 1.0);
	}

	/** How long a standing man's shadow is on level ground, metres, by the sun's way up (the sine of its height): never
	 * under half a metre (the sun overhead) and never past 7, a winter's low sun. */
	inline double CastLength(double SunUp)
	{
		const double Up = std::clamp(SunUp, 0.02, 1.0);
		return std::clamp(1.7 * std::sqrt(std::max(0.0, 1.0 - Up * Up)) / Up, 0.5, 7.0);
	}

	/** A body at rest: which way he fell is not known here, so a round shade a metre across at 0.75. */
	inline Shape Body()
	{
		Shape S = Standing();
		S.LoX = -0.5;
		S.LoY = -0.5;
		S.HiX = 0.5;
		S.HiY = 0.5;
		S.Corner = 0.5;
		S.Deep = 0.4;
		S.Belly = 0.75;
		S.Edge = 0.85;
		S.Feather = 0.35;
		return S;
	}

	/** A man's shade in the general's view where he throws no shadow of his own there (a closed sky, a cloud, a wood, or
	 * lying down): the near view's, Wide times as big and taking Deeper times as much of the ground's light. Made for the
	 * near view it is a pixel or two from 250 m, and nothing else shows a man in drab on a gray day: 64 of 100 were hard to
	 * see in Poland, 59 in Burma (the land tester's LOOKS12-3). Wider than this a lying man wears a halo. */
	inline Shape FromHigh(const Shape& Laid, double Wide, double Deeper)
	{
		Shape S = Laid;
		for (double* L : { &S.LoX, &S.LoY, &S.HiX, &S.HiY, &S.Corner, &S.Deep, &S.Feather }) *L *= Wide;
		auto Darker = [Deeper](double Light) { return std::pow(1.0 - std::min(0.9, Deeper * (1.0 - std::pow(Light, 2.2))), 1.0 / 2.2); };
		S.Belly = Darker(Laid.Belly);
		S.Edge = Darker(Laid.Edge);
		return S;
	}
	/** How far the shade of a far man goes from the day's to the evening's, 0 to 1, by the sun's height in degrees: whole
	 * under 14, none from 20 up. Under a low sun a wood's shadow lies across a third of the field, and 69 of 100 men in one
	 * were hard to see from above, 38 with a shade 1.6 times as wide and as dark (the woods' shadows, row "woodshade"); the
	 * light lies so long there that nobody reads it as a halo. */
	inline double Evening(double SunUp) { return std::clamp((20.0 - SunUp) / 6.0, 0.0, 1.0); }
	inline Shape StandingFar(double SunUp = 90.0) { return FromHigh(Standing(), 1.4 + 0.2 * Evening(SunUp), 1.5 + 0.1 * Evening(SunUp)); }
	inline Shape ProneFar(double SunUp = 90.0) { return FromHigh(Prone(), 1.25 + 0.35 * Evening(SunUp), 1.4 + 0.2 * Evening(SunUp)); }
}
