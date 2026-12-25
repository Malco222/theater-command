// The stage's own sea, M_StageSea, for the cloud's pictures (look.cpp, "stage=2"): the sums that Tools/build_content.py's
// build_stage_sea wires together for an open sea, with the numbers AAirStage::MovingSea and AAirStage::RaiseSea give it for a
// fleet action's wind. A hand's copy: the graph is nodes, not a text both could read. It leaves out the shore (there is none in a
// fleet action) and the whitecaps (look.cpp's CapsAt); the gusts' picture is a stand-in of the same size.
#pragma once

#include "chip.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace StageSea
{
	using Chip::float2;
	using Chip::float3;
	using Chip::float4;

	constexpr int Side = 512;

	inline uint32_t Hash(uint32_t X, uint32_t Y, uint32_t Seed)
	{
		uint32_t H = X * 374761393u + Y * 668265263u + Seed * 2246822519u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return H ^ (H >> 16);
	}
	inline int Wrap(int Value, int Period)
	{
		const int M = Value % Period;
		return M < 0 ? M + Period : M;
	}
	/** CampaignTextures' Noise and Layered. */
	inline float Noise(float X, float Y, int Period, uint32_t Seed)
	{
		const int X0 = static_cast<int>(std::floor(X)), Y0 = static_cast<int>(std::floor(Y));
		const float Fx = X - static_cast<float>(X0), Fy = Y - static_cast<float>(Y0);
		auto Corner = [&](int I, int J, float Dx, float Dy)
		{
			const uint32_t H = Hash(static_cast<uint32_t>(Wrap(I, Period)), static_cast<uint32_t>(Wrap(J, Period)), Seed);
			const float Angle = static_cast<float>(H & 0xFFFF) * (6.2831853f / 65536.0f);
			return std::cos(Angle) * Dx + std::sin(Angle) * Dy;
		};
		const float U = Fx * Fx * Fx * (Fx * (Fx * 6.0f - 15.0f) + 10.0f), V = Fy * Fy * Fy * (Fy * (Fy * 6.0f - 15.0f) + 10.0f);
		const float Top = std::lerp(Corner(X0, Y0, Fx, Fy), Corner(X0 + 1, Y0, Fx - 1.0f, Fy), U);
		const float Foot = std::lerp(Corner(X0, Y0 + 1, Fx, Fy - 1.0f), Corner(X0 + 1, Y0 + 1, Fx - 1.0f, Fy - 1.0f), U);
		return std::clamp(std::lerp(Top, Foot, V) * 1.5f, -1.0f, 1.0f);
	}
	inline float Layered(float U, float V, int Period, int Octaves, uint32_t Seed)
	{
		float Sum = 0.0f, Amp = 0.5f, Total = 0.0f;
		for (int O = 0; O < Octaves; ++O)
		{
			Sum += Amp * Noise(U * static_cast<float>(Period), V * static_cast<float>(Period), Period, Seed + static_cast<uint32_t>(O) * 101u);
			Total += Amp;
			Amp *= 0.5f;
			Period *= 2;
		}
		return Sum / Total;
	}

	/** CampaignTextures::MakeWaterBumps, "Ripples": two sets of slopes, four bytes a point. */
	inline std::vector<uint8_t> Ripples()
	{
		std::vector<uint8_t> Out(static_cast<size_t>(Side) * Side * 4);
		const int Periods[2] = { 7, 11 };
		const uint32_t Seeds[2] = { 61u, 67u };
		for (int K = 0; K < 2; ++K)
		{
			std::vector<float> High(static_cast<size_t>(Side) * Side);
			for (int J = 0; J < Side; ++J)
			{
				for (int I = 0; I < Side; ++I)
				{
					High[static_cast<size_t>(J) * Side + I] = Layered((static_cast<float>(I) + 0.5f) / Side, (static_cast<float>(J) + 0.5f) / Side, Periods[K], 4, Seeds[K]);
				}
			}
			auto At = [&High](int I, int J) { return High[static_cast<size_t>(Wrap(J, Side)) * Side + static_cast<size_t>(Wrap(I, Side))]; };
			auto Byte = [](float V) { return static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(V * 255.0f)), 0, 255)); };
			for (int J = 0; J < Side; ++J)
			{
				for (int I = 0; I < Side; ++I)
				{
					const float Dx = 9.0f * (At(I + 1, J) - At(I - 1, J)), Dy = 9.0f * (At(I, J + 1) - At(I, J - 1)), Long = std::sqrt(1.0f + Dx * Dx + Dy * Dy);
					uint8_t* P = &Out[(static_cast<size_t>(J) * Side + I) * 4 + static_cast<size_t>(K) * 2];
					P[0] = Byte(-Dx / Long * 0.5f + 0.5f);
					P[1] = Byte(-Dy / Long * 0.5f + 0.5f);
				}
			}
		}
		return Out;
	}

	/** What the battle hands M_StageSea (and M_SeaOil the same: AAirStage::SameWaves), in metres, east and north. */
	struct Set
	{
		float4 Waves[6]; // SwellA, SwellB, ChopA, ChopB, RippleA, RippleB
		float4 Tilts;    // SkyTilt, SkyTiltFall, SkyBend, and (by the point) how much of their lean the waves keep
		float3 Sky, High;
		double Wind = 8.0, Toward = 0.0;
		double SunHigh = 0.8;
	};

	inline Set Given(double Wind, double Toward, const float3& Sky, double SunHigh)
	{
		Set S;
		S.Wind = std::clamp(Wind, 2.0, 14.0);
		S.Toward = Toward;
		S.Sky = Sky;
		S.High = float3(Sky.x * 0.17f, Sky.y * 0.20f, Sky.z * 0.23f);
		S.SunHigh = SunHigh;
		struct Read { double Length, Off, Lean; };
		constexpr Read Reads[6] = { { 320.0, 0.0, 0.10 }, { 410.0, 14.0, 0.08 }, { 64.0, 25.0, 0.11 }, { 80.0, -18.0, 0.09 }, { 13.0, -40.0, 0.08 }, { 17.0, 55.0, 0.07 } };
		const double Chops = std::clamp(S.Wind * S.Wind / (7.5 * 7.5), 0.35, 2.4), Swells = std::clamp(S.Wind / 7.5, 0.6, 1.6), Steep = std::clamp(0.8 + 0.4 * (S.Wind - 4.0) / 7.0, 0.75, 1.25);
		for (int K = 0; K < 6; ++K)
		{
			const double Length = Reads[K].Length * (K < 2 ? Swells : K < 4 ? Chops : 1.0), Speed = std::sqrt(9.81 * (Length / 7.0) / 6.283185307);
			// (the world turns the other way round from the board, its north before its east: an angle off the wind is the other way too)
			const double Way = Toward - Reads[K].Off * 3.14159265 / 180.0;
			S.Waves[K] = float4(static_cast<float>(std::cos(Way) / Length), static_cast<float>(std::sin(Way) / Length), static_cast<float>(Speed / Length), static_cast<float>(Reads[K].Lean * (K < 4 ? Steep : 1.0)));
		}
		S.Tilts = float4(static_cast<float>(3.0 * 3.14159265 / 180.0 + 0.4 * std::atan(std::sqrt(0.003 + 0.00512 * S.Wind))), 0.1f, static_cast<float>(6.0 * 3.14159265 / 180.0), 1.0f);
		return S;
	}
	/** How much of their lean the waves keep so far off (FarDepth 3,500 m, FarLean 0.2). */
	inline float Keeps(float Off) { return 1.0f - 0.8f * std::clamp(Off / 3500.0f, 0.0f, 1.0f); }

	struct Seen
	{
		float3 Paint, Glow, Up;
		float Rough = 0.07f, Specular = 0.5f;
	};

	/** One point of it, without its whitecaps: At on the sea, Gx and Gy how it runs across the picture, V to the eye, Off how far. */
	inline Seen Water(const Set& S, const float2& At, const float2& Gx, const float2& Gy, const float3& V, float Off, double Now, const Chip::Picture& Ripples)
	{
		Chip::SeaOilFns Ink;
		const float T = static_cast<float>(Now);
		auto Lean = [&](int K) { return Ink.Wave(At, Gx, Gy, S.Waves[K], K % 2 ? 1.0f : 0.0f, T, Ripples); };
		// (the gusts' long patches, 2.4 km across the wind and 9.6 along it, their edges in fingers)
		const double Cw = std::cos(S.Toward), Sw = std::sin(S.Toward), Along = At.x * Cw + At.y * Sw - S.Wind * Now, Across = At.y * Cw - At.x * Sw;
		const float Gusts = 0.5f + 0.5f * Layered(static_cast<float>(Along / 9600.0 + 40.3), static_cast<float>(Across / 2400.0 + 40.2), 3, 3, 7u) + 0.3f * Layered(static_cast<float>(Along / 600.0 + 40.1), static_cast<float>(Across / 600.0 + 40.6), 3, 3, 11u);
		const float Gust = std::clamp(Gusts * 1.6f - 0.15f, 0.0f, 1.0f), Gusty = std::lerp(0.45f, 1.4f, Gust), Far = std::clamp(Off / 3500.0f, 0.0f, 1.0f);
		const float2 Slope = (Lean(0) + Lean(1) + (Lean(2) + Lean(3) + Lean(4) + Lean(5)) * Gusty) * Keeps(Off);
		// The paint: SeaPaint under the sun's height, the battle's tint, a slick lighter and a gust darker.
		const double Darker = 1.0 - 0.45 * std::clamp((S.SunHigh * 180.0 / 3.14159265 - 20.0) / 25.0, 0.0, 1.0);
		auto Linear = [Darker](double Byte) { const double C = Byte * Darker / 255.0; return static_cast<float>(C <= 0.04045 ? C / 12.92 : std::pow((C + 0.055) / 1.055, 2.4)); };
		const double Red = 0.92 * std::pow(1.08, 1.24), Blue = 1.12 * std::pow(0.87 / 0.97, 1.5);
		float3 Paint = float3(Linear(0x1F) * static_cast<float>(Red), Linear(0x57) * 0.95f, Linear(0x7A) * static_cast<float>(Blue)) * std::lerp(1.12f, 0.88f, Gust);
		// The sky on it.
		const float Low = std::max(V.z, 0.0f), Flat = std::max(std::sqrt(V.x * V.x + V.y * V.y), 0.2f), Toward = (Slope.x * V.x + Slope.y * V.y) / Flat;
		const float Tilt = std::max(S.Tilts.x - Low * S.Tilts.y, 0.0f) + 0.5f * Toward;
		const float2 Mirrors = Ink.Mirror(Low, Tilt, S.Tilts.z, 0.02f);
		const float Reach = Off / 5000.0f, Hazed = Reach * Reach / (1.0f + Reach * Reach);
		const float3 Above = (S.High * (1.0f - Mirrors.y) + S.Sky * Mirrors.y) * Mirrors.x;
		Seen Out;
		Out.Glow = Above * (1.0f - Hazed) + S.Sky * (0.6f * Hazed);
		Out.Paint = Paint * ((1.0f - std::min(Mirrors.x, 1.0f)) * (1.0f - Hazed));
		Out.Up = Chip::normalize(float3(Slope.x, Slope.y, 1.0f));
		Out.Rough = std::lerp(0.07f, 0.22f, Far) * std::lerp(0.3f, 1.35f, Gust);
		Out.Specular = std::lerp(0.7f, 0.4f, Gust);
		return Out;
	}
}
