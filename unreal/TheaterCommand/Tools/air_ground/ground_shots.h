// What the ground painter's cloud tests share (air_town_test.cpp, air_country_test.cpp): a check, a picture painted on four
// threads, its light, its digest and how long it takes.
#pragma once

#include "Battle/AirLand.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace GroundShots
{
	inline int Fails = 0;
	inline void Check(bool bOk, const std::string& What)
	{
		std::printf("  %s %s\n", bOk ? "ok  " : "FAIL", What.c_str());
		Fails += bOk ? 0 : 1;
	}
	inline std::string Read(const char* Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream S;
		S << In.rdbuf();
		return S.str();
	}
	inline std::string Of(const char* Words, double A, double B = 0.0, double C = 0.0)
	{
		char Line[320];
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
		std::snprintf(Line, sizeof(Line), Words, A, B, C);
#pragma GCC diagnostic pop
		return Line;
	}

	struct Shot
	{
		AirLand::Frame F;
		std::vector<uint8_t> Rgba;
		std::vector<float> High;
		double Lit(int X, int Y) const
		{
			const uint8_t* P = &Rgba[(static_cast<size_t>(Y) * static_cast<size_t>(F.W) + static_cast<size_t>(X)) * 4];
			return (P[0] + P[1] + P[2]) / 765.0;
		}
	};
	/** A picture Metres wide round a place off the aim, on four threads by Each rows. */
	inline Shot Paint(const AirLand::Painter& By, const AirLand::Place& P, double OffX, double OffY, double Metres, double Step, int Each = 8, bool bShade = true)
	{
		Shot S;
		S.F.Step = Step;
		S.F.W = S.F.H = static_cast<int>(Metres / Step + 0.5);
		S.F.X0 = P.AimX + OffX - 0.5 * Metres;
		S.F.Y0 = P.AimY + OffY - 0.5 * Metres;
		S.Rgba.resize(static_cast<size_t>(S.F.W) * static_cast<size_t>(S.F.H) * 4);
		S.High.resize(static_cast<size_t>(S.F.W) * static_cast<size_t>(S.F.H));
		const auto Share = [&](auto Fn)
		{
			std::vector<std::thread> T;
			for (int K = 0; K < 4; ++K)
			{
				T.emplace_back([&, K] { for (int Y = K * Each; Y < S.F.H; Y += 4 * Each) { Fn(Y, std::min(S.F.H, Y + Each)); } });
			}
			for (std::thread& One : T)
			{
				One.join();
			}
		};
		Share([&](int A, int B) { By.PaintRows(S.F, A, B, S.Rgba.data(), S.High.data()); });
		if (bShade && AirLand::Painter::Shades(S.F))
		{
			Share([&](int A, int B) { By.ShadeRows(S.F, A, B, S.Rgba.data(), S.High.data()); });
		}
		return S;
	}

	/** A picture's mean light. */
	inline double LightOf(const Shot& S)
	{
		double Sum = 0.0;
		for (size_t K = 0; K < S.Rgba.size(); K += 4)
		{
			for (size_t C = 0; C < 3; ++C)
			{
				Sum += std::pow(S.Rgba[K + C] / 255.0, 2.2);
			}
		}
		return Sum / static_cast<double>(S.Rgba.size());
	}

	inline uint64_t DigestOf(const Shot& S)
	{
		uint64_t Digest = 1469598103934665603ull;
		for (const uint8_t B : S.Rgba)
		{
			Digest = (Digest ^ B) * 1099511628211ull;
		}
		return Digest;
	}

	/** The best of three paintings of 4 km round a place off the aim, in seconds. */
	inline double SecondsOf(const AirLand::Painter& By, const AirLand::Place& P, double OffX = 0.0, double OffY = 0.0)
	{
		double Best = 1.0e9;
		for (int K = 0; K < 3; ++K)
		{
			const auto Began = std::chrono::steady_clock::now();
			Paint(By, P, OffX, OffY, 4096.0, 4.0);
			Best = std::min(Best, std::chrono::duration<double>(std::chrono::steady_clock::now() - Began).count());
		}
		return Best;
	}
}
