// The guns round a target on land, as a crew saw them (release 2, 24 December 2026; AIR-SCENE.md item 169). On the MacBook Air's
// raid on Bremen the bomb run's half minute had an empty sky: the show drew one burst about every second, close to a bomber, and
// only in the seconds in which the battle counted flak against the box. A heavy battery did not fire so. Its four guns fired
// together, a salvo every three or four seconds, and the black puffs hung where they burst while the box flew on into the next.
// Here some batteries aim at the box, each salvo nearer than its last until the box has moved off their reckoning and they begin
// again, and as many put up a barrage in the air the box must fly through. Looks only: what flak costs a box is the battle's,
// and a burst that hits is drawn by the show's own FlakOn and FlakKill. Its own dice, so nothing else in the show changes.
// Plain numbers and one class, for AirShow::Show::FlakField and the cloud test alike.
#pragma once

#include "Effects/TheaterFxCore.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace AirFlakField
{
	using TheaterFx::Dice;
	using TheaterFx::Vec;

	/** The batteries that fire on one box where the guns are thickest, and as it comes into their reach. */
	constexpr int Most = 6, Least = 1;
	/** Air seconds between one battery's salvos, and in which the four of a salvo burst. */
	constexpr double SalvoLeastS = 3.2, SalvoMostS = 4.4, RaggedS = 0.35;
	/** Metres: half the side of the square a salvo bursts in. */
	constexpr double SquareLeastM = 24.0, SquareMostM = 52.0;
	/** The guns that still fire as the box goes home, against as it comes. */
	constexpr double Homeward = 0.45, AwayM = 400.0;

	/** A box of level bombers under fire, in the board's metres. */
	struct Box
	{
		Vec At;               // its middle
		Vec Way;              // the way it flies, level, one long
		double ToTarget = 0.0; // metres over the ground from the aim point
		double Reach = 12000.0; // the guns' ring about it
	};

	/** How many batteries fire on a box there. */
	inline double Batteries(double ToTarget, double Reach, bool bHomeward)
	{
		if (!(Reach > 1.0) || ToTarget >= Reach) return 0.0;
		const double In = std::clamp((Reach - ToTarget) / (0.55 * Reach), 0.0, 1.0);
		return (Least + (Most - Least) * In * In * (3.0 - 2.0 * In)) * (bHomeward ? Homeward : 1.0);
	}

	/** One box's guns. */
	class Guns
	{
	public:
		explicit Guns(uint64_t Seed = 1) : Roll(Seed)
		{
			for (int K = 0; K < Most; ++K)
			{
				Battery B;
				B.bBarrage = K % 2 == 1;
				B.Next = Roll.U(0.0, SalvoMostS);
				Set.push_back(B);
				Lay(Set.back());
			}
		}

		/** Dt air seconds on: every burst of them is given to Burst(where). */
		template <typename F>
		void Step(double Dt, const Box& On, F&& Burst)
		{
			const Vec Up(0.0, 0.0, 1.0), Side(On.Way.Y, -On.Way.X, 0.0);
			for (size_t K = 0; K < Waiting.size();)
			{
				Waiting[K].In -= Dt;
				if (Waiting[K].In > 0.0) { ++K; continue; }
				Burst(Waiting[K].At);
				Waiting.erase(Waiting.begin() + static_cast<std::ptrdiff_t>(K));
			}
			// (the box has been over the target once it is AwayM farther from it than it was at its nearest)
			Nearest = std::min(Nearest, On.ToTarget);
			const double Fire = Batteries(On.ToTarget, On.Reach, On.ToTarget > Nearest + AwayM);
			for (size_t K = 0; K < Set.size(); ++K)
			{
				Battery& B = Set[K];
				B.Next -= Dt;
				if (B.Next > 0.0) continue;
				B.Next = Roll.U(SalvoLeastS, SalvoMostS);
				// (a battery of the ring's edge fires with its share, so that the fire grows by salvos and not by steps)
				const double Share = std::clamp(Fire - static_cast<double>(K), 0.0, 1.0);
				const bool bFires = Roll.U() < Share;
				if (B.Left <= 0) Lay(B);
				Vec At;
				if (B.bBarrage)
				{
					// (in the air the box must fly through, to some twenty seconds ahead of it)
					const double Ahead = Roll.U(250.0, 2600.0);
					const double Aside = Roll.U(-650.0, 650.0);
					const double High = Roll.U(-150.0, 130.0);
					At = On.At + On.Way * Ahead + Side * Aside + Up * High;
				}
				else
				{
					const double Ahead = Roll.Bell() * 60.0;
					const double Aside = Roll.Bell() * 60.0;
					const double High = Roll.Bell() * 34.0;
					At = On.At + On.Way * (B.Off.X + Ahead) + Side * (B.Off.Y + Aside) + Up * (B.Off.Z + High);
					B.Off = B.Off * 0.62;
				}
				--B.Left;
				if (!bFires) continue;
				const double Turn = Roll.U(0.0, 6.283185307179586), Half = Roll.U(SquareLeastM, SquareMostM);
				for (int J = 0; J < 4; ++J)
				{
					const double A = Turn + 1.5707963267948966 * J;
					const double Off = Half * Roll.U(0.75, 1.45);
					const double High = Roll.U(-0.45, 0.45) * Half;
					Late L;
					L.At = At + Vec(std::cos(A) * Off, std::sin(A) * Off, High);
					L.In = Roll.U(0.0, RaggedS);
					Waiting.push_back(L);
				}
			}
		}

	private:
		struct Battery
		{
			bool bBarrage = false;
			double Next = 0.0;
			int Left = 0;  // salvos until it reckons anew
			Vec Off;       // how far out its aim is: ahead of the box's middle, to its right, over it
		};
		struct Late { Vec At; double In = 0.0; };

		void Lay(Battery& B)
		{
			B.Left = Roll.Whole(4, 7);
			B.Off.X = Roll.Bell() * 260.0;
			B.Off.Y = Roll.Bell() * 300.0;
			B.Off.Z = -std::fabs(Roll.Bell()) * 170.0; // (too low at first, and walked up to the box)
		}

		Dice Roll;
		std::vector<Battery> Set;
		std::vector<Late> Waiting;
		double Nearest = 1e12;
	};
}
