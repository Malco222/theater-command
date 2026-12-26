#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * The smoke, fire and spray that stand between the eye and a searchlight's shaft (26 December 2026). Engine-free: the scene
 * (FSeaNight) and Tools/sea_waves/sea_night_test.cpp use the same lines.
 *
 * The shafts, their lamps and the star shells are one mesh that the engine draws over everything the effects kit laid, so a
 * searchlight five miles off shone straight through the black smoke of a ship that burned beside the camera. Drawn before the
 * kit's they would vanish in smoke that lies behind them. So each place on a shaft asks here how much of its light comes
 * through what the kit laid nearer to the eye.
 */
namespace SeaNight
{
	/** A shaft is asked for at every eighth of its rings; between them its light is shared. */
	constexpr int VeilStep = 8;
	class Veil
	{
	public:
		/** What the kit laid last: its puffs' points and colors (TheaterFx::Battle's Points and Colours, PerPuff points a puff:
		 * its middle, then two rings of points from its lower left corner on), and the eye in the same places. */
		template <class Vec, class Place>
		void Take(const std::vector<Vec>& Points, const std::vector<uint8_t>& Rgba, int Puffs, int PerPuff, const Place& Eye)
		{
			Clear();
			Is = P{ Eye.X, Eye.Y, Eye.Z };
			const int Ring = (PerPuff - 1) / 2;
			if (Ring < 4)
			{
				return;
			}
			const size_t Each = static_cast<size_t>(PerPuff), Have = std::min(Points.size() / Each, Rgba.size() / (4 * Each));
			for (size_t K = 0, Many = std::min(Have, static_cast<size_t>(std::max(Puffs, 0))); K < Many; ++K)
			{
				const double Hides = Rgba[(K * Each) * 4 + 3] / 255.0;
				if (Hides < Faint)
				{
					continue;
				}
				P Corner[4];
				for (int C = 0; C < 4; ++C)
				{
					const Vec& At = Points[K * Each + 1 + static_cast<size_t>(Ring + C * Ring / 4)];
					Corner[C] = P{ At.X - Is.X, At.Y - Is.Y, At.Z - Is.Z };
				}
				Piece One;
				One.Middle = (Corner[0] + Corner[1] + Corner[2] + Corner[3]) * 0.25;
				const P Across = (Corner[1] + Corner[2] - Corner[0] - Corner[3]) * 0.25, Up = (Corner[2] + Corner[3] - Corner[0] - Corner[1]) * 0.25;
				const double Wide2 = Across.Dot(Across), High2 = Up.Dot(Up);
				One.Off2 = One.Middle.Dot(One.Middle);
				One.Reach2 = Wide2 + High2;
				if (Wide2 < 1e-6 || High2 < 1e-6 || One.Reach2 < Small * Small * One.Off2)
				{
					continue;
				}
				One.Across = Across * (1.0 / Wide2);
				One.Up = Up * (1.0 / High2);
				One.Faces = Across.Cross(Up);
				One.Lies = One.Faces.Dot(One.Middle);
				One.Hides = Hides;
				Pieces.push_back(One);
			}
		}
		void Clear()
		{
			Pieces.clear();
			Near.clear();
		}
		bool IsEmpty() const { return Pieces.empty(); }

		/** Before Left is asked: the lights lie between these two places (one shaft; the same place twice for one lamp). Only
		 * the pieces that can stand before one of them are gone through then, a few dozen instead of thousands. */
		template <class Place>
		void Between(const Place& One, const Place& Other)
		{
			Near.clear();
			const P Across = P{ One.X - Is.X, One.Y - Is.Y, One.Z - Is.Z }.Cross(P{ Other.X - Is.X, Other.Y - Is.Y, Other.Z - Is.Z });
			const double Size2 = Across.Dot(Across);
			for (size_t K = 0; K < Pieces.size(); ++K)
			{
				const double Off = Pieces[K].Middle.Dot(Across);
				if (Off * Off <= Pieces[K].Reach2 * Size2 || Size2 < 1.0)
				{
					Near.push_back(K);
				}
			}
		}

		/** How much of a light at this place (one between the two last told to Between) comes through to the eye, 0 to 1. */
		template <class Place>
		double Left(const Place& Light) const
		{
			const P Off{ Light.X - Is.X, Light.Y - Is.Y, Light.Z - Is.Z };
			const double Far = std::sqrt(Off.Dot(Off));
			if (Far < 1e-6)
			{
				return 1.0;
			}
			const P Way = Off * (1.0 / Far);
			double Through = 1.0;
			for (const size_t K : Near)
			{
				const Piece& One = Pieces[K];
				const double Along = One.Middle.Dot(Way);
				if (Along <= 0.0 || One.Off2 - Along * Along > One.Reach2)
				{
					continue;
				}
				const double Turned = One.Faces.Dot(Way), At = std::abs(Turned) > 1e-9 ? One.Lies / Turned : -1.0;
				if (At <= 0.0 || At >= Far)
				{
					continue; // (behind the light, or the eye looks along its edge)
				}
				const P Hit = Way * At - One.Middle;
				const double U = Hit.Dot(One.Across), V = Hit.Dot(One.Up), Out = std::sqrt(U * U + V * V);
				if (Out < 1.0)
				{
					const double In = std::min(1.0, (1.0 - Out) / (1.0 - Solid));
					Through *= 1.0 - One.Hides * In * In * (3.0 - 2.0 * In);
					if (Through < 0.01)
					{
						return 0.0;
					}
				}
			}
			return Through;
		}

	private:
		/** Fainter than this a puff hides nothing worth asking for, nor does one smaller to the eye than this share of its way
		 * off. A piece of smoke is whole out to Solid of its half width and thins out to nothing at its edge. */
		static constexpr double Faint = 0.05, Small = 0.002, Solid = 0.55;
		struct P
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
			P operator+(const P& O) const { return P{ X + O.X, Y + O.Y, Z + O.Z }; }
			P operator-(const P& O) const { return P{ X - O.X, Y - O.Y, Z - O.Z }; }
			P operator*(double S) const { return P{ X * S, Y * S, Z * S }; }
			double Dot(const P& O) const { return X * O.X + Y * O.Y + Z * O.Z; }
			P Cross(const P& O) const { return P{ Y * O.Z - Z * O.Y, Z * O.X - X * O.Z, X * O.Y - Y * O.X }; }
		};
		struct Piece
		{
			P Middle, Across, Up, Faces; // (from the eye; Across and Up over their own squares)
			double Off2 = 0.0, Reach2 = 0.0, Lies = 0.0, Hides = 0.0;
		};
		P Is;
		std::vector<Piece> Pieces;
		std::vector<size_t> Near; // (those of them that Between kept)
	};
}
