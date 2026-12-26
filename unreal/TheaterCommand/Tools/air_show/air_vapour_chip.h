#pragma once

// The trails' chip arithmetic (Source/TheaterCommand/Battle/AirVapourChip.inl) in C++, for the cloud's test and
// drawings: the same text M_AirVapour runs on the graphics chip, given the few HLSL types and functions it uses.

#include <algorithm>
#include <cmath>

namespace AirVapourChipCpp
{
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
	inline float3 operator+(const float3& A, const float3& B) { return float3(A.x + B.x, A.y + B.y, A.z + B.z); }
	inline float3 operator*(const float3& A, float S) { return float3(A.x * S, A.y * S, A.z * S); }
	inline float max(float A, float B) { return A > B ? A : B; }
	inline float min(float A, float B) { return A < B ? A : B; }
	inline float clamp(float V, float A, float B) { return min(max(V, A), B); }
	inline float sqrt(float V) { return std::sqrt(V); }
	inline float abs(float V) { return std::fabs(V); }
	inline float exp(float V) { return std::exp(V); }

#include "Battle/AirVapourChip.inl"
}
