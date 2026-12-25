#pragma once

// How a field lies (Battle/LandRowsChip.inl) in C++: the same text M_LandFields runs on the graphics chip, given the few
// HLSL types and functions it uses, and nothing else. For the cloud's painter (Tools/land_field).

#include <cmath>

namespace LandRowsChipCpp
{
	struct float2
	{
		float x = 0.0f, y = 0.0f;
		float2() = default;
		float2(float X, float Y) : x(X), y(Y) {}
	};
	struct float3
	{
		float x = 0.0f, y = 0.0f, z = 0.0f;
		float3() = default;
		float3(float X, float Y, float Z) : x(X), y(Y), z(Z) {}
	};
	struct float4
	{
		float x = 0.0f, y = 0.0f, z = 0.0f, w = 0.0f;
		float4() = default;
		float4(float X, float Y, float Z, float W) : x(X), y(Y), z(Z), w(W) {}
	};

	inline float4 operator+(const float4& A, const float4& B) { return float4(A.x + B.x, A.y + B.y, A.z + B.z, A.w + B.w); }
	inline float4 operator*(const float4& A, float S) { return float4(A.x * S, A.y * S, A.z * S, A.w * S); }
	inline float abs(float V) { return std::fabs(V); }
	inline float floor(float V) { return std::floor(V); }
	inline float sin(float V) { return std::sin(V); }
	inline float cos(float V) { return std::cos(V); }
	inline float sqrt(float V) { return std::sqrt(V); }
	inline float exp(float V) { return std::exp(V); }
	inline float max(float A, float B) { return A > B ? A : B; }
	inline float min(float A, float B) { return A < B ? A : B; }
	inline float clamp(float V, float A, float B) { return min(max(V, A), B); }

#include "Battle/LandRowsChip.inl"
}
