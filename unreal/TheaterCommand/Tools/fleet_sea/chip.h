#pragma once
// Stand-ins for the shader's types and calls, so that Battle/FleetSeaInk.inl compiles as C++ (Tools/fleet_sea).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace Chip
{
	struct float2 { float x = 0, y = 0; float2() = default; float2(float X, float Y) : x(X), y(Y) {} };
	struct float3 { float x = 0, y = 0, z = 0; float3() = default; float3(float X, float Y, float Z) : x(X), y(Y), z(Z) {} };
	struct float4 { float x = 0, y = 0, z = 0, w = 0; float4() = default; float4(float X, float Y, float Z, float W) : x(X), y(Y), z(Z), w(W) {} };
	inline float2 operator+(float2 a, float2 b) { return { a.x + b.x, a.y + b.y }; }
	inline float2 operator-(float2 a, float2 b) { return { a.x - b.x, a.y - b.y }; }
	inline float2 operator*(float2 a, float s) { return { a.x * s, a.y * s }; }
	inline float3 operator+(float3 a, float3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
	inline float3 operator-(float3 a, float3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
	inline float3 operator*(float3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
	inline float4 operator+(float4 a, float4 b) { return { a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w }; }
	inline float4 operator*(float4 a, float s) { return { a.x * s, a.y * s, a.z * s, a.w * s }; }
	inline float saturate(float x) { return std::min(std::max(x, 0.0f), 1.0f); }
	inline float clamp(float x, float a, float b) { return std::min(std::max(x, a), b); }
	inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
	inline float3 lerp(float3 a, float3 b, float t) { return a + (b - a) * t; }
	inline float3 normalize(float3 v) { const float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); return v * (1.0f / std::max(l, 1e-12f)); }
	inline float max(float a, float b) { return a > b ? a : b; }
	inline float min(float a, float b) { return a < b ? a : b; }
	inline float sin(float x) { return std::sin(x); }
	inline float cos(float x) { return std::cos(x); }
	inline float exp(float x) { return std::exp(x); }
	inline float log(float x) { return std::log(x); }
	inline float log2(float x) { return std::log2(x); }
	inline float pow(float x, float y) { return std::pow(std::max(x, 0.0f), y); }
	inline float sqrt(float x) { return std::sqrt(x); }
	inline float abs(float x) { return std::fabs(x); }
	inline float asin(float x) { return std::asin(x); }
	inline float floor(float x) { return std::floor(x); }

	/** A picture as the chip holds one: level after level of four numbers a point, repeated past its edges or held at them. */
	struct Picture
	{
		int Side = 0, Levels = 0;
		bool bRepeats = true;
		std::vector<float> At;    // four a point
		std::vector<size_t> From; // where each level begins, in points

		void Shape(int InSide, int InLevels, bool bInRepeats)
		{
			Side = InSide;
			Levels = InLevels;
			bRepeats = bInRepeats;
			From.clear();
			size_t Points = 0;
			for (int L = 0; L < Levels; ++L)
			{
				From.push_back(Points);
				const size_t S = static_cast<size_t>(std::max(Side >> L, 1));
				Points += S * S;
			}
			At.assign(Points * 4, 0.0f);
		}
		/** The first level given, the smaller ones made: each the mean of four. */
		void Shrink()
		{
			for (int L = 1; L < Levels; ++L)
			{
				const int S = std::max(Side >> L, 1), Big = std::max(Side >> (L - 1), 1);
				const float* U = At.data() + From[static_cast<size_t>(L - 1)] * 4;
				float* D = At.data() + From[static_cast<size_t>(L)] * 4;
				for (int Y = 0; Y < S; ++Y)
				{
					for (int X = 0; X < S; ++X)
					{
						for (int C = 0; C < 4; ++C)
						{
							D[(Y * S + X) * 4 + C] = 0.25f * (U[(2 * Y * Big + 2 * X) * 4 + C] + U[(2 * Y * Big + 2 * X + 1) * 4 + C] + U[((2 * Y + 1) * Big + 2 * X) * 4 + C] + U[((2 * Y + 1) * Big + 2 * X + 1) * 4 + C]);
						}
					}
				}
			}
		}
		float4 Eased(float2 Uv, int L) const
		{
			const int S = std::max(Side >> L, 1);
			const float U = Uv.x * static_cast<float>(S) - 0.5f, V = Uv.y * static_cast<float>(S) - 0.5f;
			const float Fu = std::floor(U), Fv = std::floor(V), A = U - Fu, B = V - Fv;
			const long long X0 = static_cast<long long>(Fu), Y0 = static_cast<long long>(Fv);
			auto Put = [&](long long X) { return bRepeats ? static_cast<int>(((X % S) + S) % S) : static_cast<int>(std::clamp<long long>(X, 0, S - 1)); };
			const int Xa = Put(X0), Xb = Put(X0 + 1), Ya = Put(Y0), Yb = Put(Y0 + 1);
			const float* P = At.data() + From[static_cast<size_t>(L)] * 4;
			const float* P00 = P + (Ya * S + Xa) * 4;
			const float* P10 = P + (Ya * S + Xb) * 4;
			const float* P01 = P + (Yb * S + Xa) * 4;
			const float* P11 = P + (Yb * S + Xb) * 4;
			float Out[4];
			for (int C = 0; C < 4; ++C)
			{
				Out[C] = (P00[C] * (1 - A) + P10[C] * A) * (1 - B) + (P01[C] * (1 - A) + P11[C] * A) * B;
			}
			return { Out[0], Out[1], Out[2], Out[3] };
		}
		float4 Level(float2 Uv, float L) const
		{
			const float K = clamp(L, 0.0f, static_cast<float>(Levels - 1));
			const int A = static_cast<int>(K), B = std::min(A + 1, Levels - 1);
			const float F = K - static_cast<float>(A);
			return Eased(Uv, A) * (1.0f - F) + Eased(Uv, B) * F;
		}
		/** As a chip reads with up to Most readings along the longer way (anisotropy). */
		static inline int Most = 8;
		float4 Grad(float2 Uv, float2 Gx, float2 Gy) const
		{
			const float S = static_cast<float>(Side);
			const float A = std::hypot(Gx.x, Gx.y) * S, B = std::hypot(Gy.x, Gy.y) * S;
			const float Big = std::max(std::max(A, B), 1e-6f), Small = std::max(std::min(A, B), 1e-6f);
			const int Reads = std::clamp(static_cast<int>(std::ceil(Big / Small - 1e-3f)), 1, Most);
			const float L = std::log2(std::max(Big / static_cast<float>(Reads), 1e-6f));
			if (Reads == 1)
			{
				return Level(Uv, L);
			}
			const float2 Along = A >= B ? Gx : Gy;
			float4 Sum;
			for (int K = 0; K < Reads; ++K)
			{
				const float T = (static_cast<float>(K) + 0.5f) / static_cast<float>(Reads) - 0.5f;
				Sum = Sum + Level(Uv + Along * T, L);
			}
			return Sum * (1.0f / static_cast<float>(Reads));
		}
	};

#define FS_TEXTURE(Name) const Picture& Name
#define FS_TEXTURES4(Name) const Picture& Name##0, const Picture& Name##1, const Picture& Name##2, const Picture& Name##3
#define FS_GIVEN(Name) Name
#define FS_READ(Name, Uv, X, Y) (Name).Grad(Uv, X, Y)
#define FS_READ_AT(Name, Uv, Lod) (Name).Level(Uv, Lod)
#define FS_OUT(Type) Type&
#define FS_BRANCH
#include "Battle/FleetSeaInk.inl"
#include "Battle/SeaFoamInk.inl"
#include "Battle/HullWashInk.inl"
}
