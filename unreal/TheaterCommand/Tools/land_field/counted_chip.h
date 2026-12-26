// The words of a shader's text (Battle/*.inl) as C++ whose numbers count what is done with them: how many sums a point of the picture
// costs, and how many pictures it reads. For the tools that lay an older text of an ink beside a newer one (same_ground.cpp,
// same_wall.cpp): every way through the text that a point does not take costs it nothing, as on the chip.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace
{
	long long Sums = 0, Reads = 0;

	/** A number that counts what is done with it. */
	struct FCounted
	{
		float V = 0.0f;
		FCounted() = default;
		FCounted(float A) : V(A) {}
		FCounted(double A) : V(static_cast<float>(A)) {}
		FCounted(int A) : V(static_cast<float>(A)) {}
	};
	FCounted operator+(FCounted A, FCounted B) { ++Sums; return A.V + B.V; }
	FCounted operator-(FCounted A, FCounted B) { ++Sums; return A.V - B.V; }
	FCounted operator*(FCounted A, FCounted B) { ++Sums; return A.V * B.V; }
	FCounted operator/(FCounted A, FCounted B) { ++Sums; return A.V / B.V; }
	FCounted operator-(FCounted A) { return -A.V; }
	bool operator<(FCounted A, FCounted B) { ++Sums; return A.V < B.V; }
	bool operator>(FCounted A, FCounted B) { ++Sums; return A.V > B.V; }
	bool operator<=(FCounted A, FCounted B) { ++Sums; return A.V <= B.V; }
	bool operator>=(FCounted A, FCounted B) { ++Sums; return A.V >= B.V; }

	/** One of four numbers of a made-up picture, 0 to 1, going round each 1: three sizes of smooth chance, each gone where Lod blurs it. */
	inline float MadeUp(int Which, int Channel, float U, float V, float Lod)
	{
		const auto Of = [&](int X, int Y, int Size)
		{
			uint32_t H = static_cast<uint32_t>(((X % Size) + Size) % Size) * 374761393u + static_cast<uint32_t>(((Y % Size) + Size) % Size) * 668265263u + static_cast<uint32_t>(Which * 31 + Channel * 7 + Size) * 2246822519u;
			H = (H ^ (H >> 13)) * 1274126177u;
			return static_cast<float>((H ^ (H >> 16)) & 0xffffu) / 65535.0f;
		};
		float Sum = 0.0f;
		for (const int Size : { 16, 128, 1024 })
		{
			const float X = U * static_cast<float>(Size), Y = V * static_cast<float>(Size), Fx = std::floor(X), Fy = std::floor(Y), A = X - Fx, B = Y - Fy;
			const int I = static_cast<int>(Fx), J = static_cast<int>(Fy);
			const float N = (Of(I, J, Size) * (1.0f - A) + Of(I + 1, J, Size) * A) * (1.0f - B) + (Of(I, J + 1, Size) * (1.0f - A) + Of(I + 1, J + 1, Size) * A) * B - 0.5f;
			Sum += N * std::clamp(12.0f - std::log2(static_cast<float>(Size)) - Lod, 0.0f, 1.0f);
		}
		return std::clamp(Channel == 3 ? 0.80f + 0.9f * Sum : 0.5f + 0.8f * Sum, 0.0f, 1.0f);
	}
}

// (an ink's words for pictures: which it is, and a reading that is counted)
#define LT_TEXTURE(Name) int Name
#define LT_READ_LOD(Name, Uv, Lod) ReadAt(Name, Uv, Lod)
#define LT_READ(Name, Uv, Gx, Gy) ReadBy(Name, Uv, Gx, Gy)

// (what a shader has of itself, for a namespace in which "float" is FCounted. A swizzle, an abs and a saturate cost the chip nothing;
// a saturate of what is no number is nought there.)
#define CHIP_WORDS \
	struct float2 { float x, y; float2() = default; float2(float X, float Y) : x(X), y(Y) {} }; \
	struct float3 { float x, y, z; float3() = default; float3(float X, float Y, float Z) : x(X), y(Y), z(Z) {} }; \
	struct float4 { float x, y, z, w; float4() = default; float4(float X, float Y, float Z, float W) : x(X), y(Y), z(Z), w(W) {} }; \
	inline float3 operator+(const float3& A, const float3& B) { return float3(A.x + B.x, A.y + B.y, A.z + B.z); } \
	inline float3 operator-(const float3& A, const float3& B) { return float3(A.x - B.x, A.y - B.y, A.z - B.z); } \
	inline float3 operator*(const float3& A, float S) { return float3(A.x * S, A.y * S, A.z * S); } \
	inline float4 operator+(const float4& A, const float4& B) { return float4(A.x + B.x, A.y + B.y, A.z + B.z, A.w + B.w); } \
	inline float4 operator*(const float4& A, float S) { return float4(A.x * S, A.y * S, A.z * S, A.w * S); } \
	inline float abs(float A) { return std::fabs(A.V); } \
	inline float saturate(float A) { return A.V > 0.0f ? std::min(A.V, 1.0f) : 0.0f; } \
	inline float lerp(float A, float B, float T) { return A + (B - A) * T; } \
	inline float floor(float A) { ++Sums; return std::floor(A.V); } \
	inline float sin(float A) { Sums += 4; return std::sin(A.V); } \
	inline float cos(float A) { Sums += 4; return std::cos(A.V); } \
	inline float sqrt(float A) { Sums += 2; return std::sqrt(A.V); } \
	inline float exp(float A) { Sums += 2; return std::exp(A.V); } \
	inline float max(float A, float B) { ++Sums; return A.V > B.V ? A : B; } \
	inline float min(float A, float B) { ++Sums; return A.V < B.V ? A : B; } \
	inline float clamp(float A, float B, float C) { ++Sums; return std::min(std::max(A.V, B.V), C.V); } \
	inline float4 ReadAt(int Name, float2 Uv, float Lod) \
	{ \
		++Reads; \
		return float4(MadeUp(Name, 0, Uv.x.V, Uv.y.V, Lod.V), MadeUp(Name, 1, Uv.x.V, Uv.y.V, Lod.V), MadeUp(Name, 2, Uv.x.V, Uv.y.V, Lod.V), MadeUp(Name, 3, Uv.x.V, Uv.y.V, Lod.V)); \
	} \
	inline float4 ReadBy(int Name, float2 Uv, float2 Gx, float2 Gy) \
	{ \
		return ReadAt(Name, Uv, std::max(0.0f, std::log2(2048.0f * std::max({ std::hypot(Gx.x.V, Gx.y.V), std::hypot(Gy.x.V, Gy.y.V), 1e-6f })))); \
	}
