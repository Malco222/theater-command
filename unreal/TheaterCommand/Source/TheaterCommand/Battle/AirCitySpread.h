// What Battle/AirCityBlaze and Battle/AirCityHouses share: dice that fall the same on every machine, and the way a fire goes
// through a town. For those two files only.
#pragma once

#include "AirCityBlaze.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <queue>
#include <utility>
#include <vector>

namespace AirCityFire
{
	/** 0 to 1, the same on every machine for the same numbers. */
	inline double Share(uint32_t A, uint32_t B, uint32_t C)
	{
		uint32_t H = (A * 2654435761u) ^ ((B + 0x9E3779B9u) * 0x85EBCA6Bu) ^ ((C + 0x7F4A7C15u) * 0xC2B2AE35u);
		H ^= H >> 16;
		H *= 0x85EBCA6Bu;
		H ^= H >> 13;
		H *= 0xC2B2AE35u;
		H ^= H >> 16;
		return static_cast<double>(H) / 4294967296.0;
	}

	/** The same, even from one texel to the next and changing over Wide of them. */
	inline double Even(uint32_t Seed, int K, int J, double Wide)
	{
		const double X = K / Wide, Y = J / Wide, KX = std::floor(X), KY = std::floor(Y);
		auto Ease = [](double U) { return U * U * (3.0 - 2.0 * U); };
		const double FX = Ease(X - KX), FY = Ease(Y - KY);
		auto At = [&](int DX, int DY) { return Share(Seed, static_cast<uint32_t>(static_cast<int>(KX) + DX), static_cast<uint32_t>(static_cast<int>(KY) + DY)); };
		const double Low = At(0, 0) + (At(1, 0) - At(0, 0)) * FX, High = At(0, 1) + (At(1, 1) - At(0, 1)) * FX;
		return Low + (High - Low) * FY;
	}

	/** What stands on one point of the ground a fire goes over. */
	enum class Stands : uint8_t { Burns, Open, Water };

	/** How far a fire got, in the order it did. */
	struct SpreadOver
	{
		std::vector<size_t> Order;
		std::vector<double> Cost;
	};

	/**
	 * Out from the point From, always on from whatever the fire has reached soonest (Dijkstra's way), until Most points are
	 * its own. What bTaken says another fire has, it goes past and leaves alone, so two that meet are one wider fire. Uneven
	 * says how hard each point is to cross, 1 the usual. Rows run south; (WayX, WayY): the way the wind blows, a unit vector.
	 */
	template <class TUneven, class TTaken>
	SpreadOver SpreadFrom(const std::vector<Stands>& Ground, int W, int H, size_t From, size_t Most, const BlazeTune& How, double WayX, double WayY, TUneven&& Uneven, TTaken&& bTaken)
	{
		SpreadOver Out;
		const size_t Row = static_cast<size_t>(W);
		Out.Cost.assign(Ground.size(), std::numeric_limits<double>::infinity());
		std::vector<uint8_t> Done(Ground.size(), 0);
		using Reached = std::pair<double, size_t>;
		std::priority_queue<Reached, std::vector<Reached>, std::greater<Reached>> Next;
		Out.Cost[From] = 0.0;
		Next.push({ 0.0, From });
		while (!Next.empty() && Out.Order.size() < Most)
		{
			const Reached At = Next.top();
			Next.pop();
			const size_t I = At.second;
			if (Done[I])
			{
				continue;
			}
			Done[I] = 1;
			if (!bTaken(I))
			{
				Out.Order.push_back(I);
			}
			const int K = static_cast<int>(I % Row), J = static_cast<int>(I / Row);
			for (int DJ = -1; DJ <= 1; ++DJ)
			{
				for (int DK = -1; DK <= 1; ++DK)
				{
					const int NK = K + DK, NJ = J + DJ;
					if ((DK == 0 && DJ == 0) || NK < 0 || NJ < 0 || NK >= W || NJ >= H)
					{
						continue;
					}
					const size_t N = static_cast<size_t>(NJ) * Row + static_cast<size_t>(NK);
					if (Done[N] || Ground[N] == Stands::Water)
					{
						continue;
					}
					const double Long = std::hypot(static_cast<double>(DK), static_cast<double>(DJ));
					const double With = (DK * WayX - DJ * WayY) / Long; // (1 straight down the wind)
					const double Odd = 0.35 + 1.5 * Uneven(NK, NJ);
					const double Whole = At.first + Long * (Ground[N] == Stands::Burns ? 1.0 : How.Street) * Odd / (1.0 + How.Downwind * With);
					if (Whole < Out.Cost[N])
					{
						Out.Cost[N] = Whole;
						Next.push({ Whole, N });
					}
				}
			}
		}
		return Out;
	}

	/** Seconds after its first moment that a fire is Way (0 to 1) of all it will have. */
	inline double ReachedAfter(double Way, const BlazeTune& How)
	{
		const double Past = (Way - How.Lit) / std::max(1.0 - How.Lit, 1e-6);
		return Past <= 0.0 ? How.Catch * Way / std::max(How.Lit, 1e-6) : How.Catch + (How.Spread - How.Catch) * std::pow(Past, 1.35); // (ever slower as its edge grows)
	}
}
