#pragma once

// The dressed men's chip arithmetic (Source/TheaterCommand/Battle/LandClothChip.inl) in C++, for the cloud test: the same
// text M_LandCloth runs on the graphics chip, given the few HLSL types and functions it uses, and nothing else.

#include <cmath>

namespace LandClothChipCpp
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

	inline float3 operator+(const float3& A, const float3& B) { return float3(A.x + B.x, A.y + B.y, A.z + B.z); }
	inline float3 operator-(const float3& A, const float3& B) { return float3(A.x - B.x, A.y - B.y, A.z - B.z); }
	inline float3 operator*(const float3& A, float S) { return float3(A.x * S, A.y * S, A.z * S); }
	inline float3 operator/(const float3& A, float S) { return float3(A.x / S, A.y / S, A.z / S); }
	inline float4 operator+(const float4& A, const float4& B) { return float4(A.x + B.x, A.y + B.y, A.z + B.z, A.w + B.w); }
	inline float4 operator-(const float4& A, const float4& B) { return float4(A.x - B.x, A.y - B.y, A.z - B.z, A.w - B.w); }
	inline float4 operator*(const float4& A, float S) { return float4(A.x * S, A.y * S, A.z * S, A.w * S); }
	inline float dot(const float3& A, const float3& B) { return A.x * B.x + A.y * B.y + A.z * B.z; }
	inline float3 cross(const float3& A, const float3& B) { return float3(A.y * B.z - A.z * B.y, A.z * B.x - A.x * B.z, A.x * B.y - A.y * B.x); }
	inline float sqrt(float V) { return std::sqrt(V); }
	inline float exp2(float V) { return std::exp2(V); }
	inline float pow(float V, float E) { return std::pow(V, E); }
	inline float floor(float V) { return std::floor(V); }
	inline float max(float A, float B) { return A > B ? A : B; }
	inline float min(float A, float B) { return A < B ? A : B; }
	inline float clamp(float V, float A, float B) { return min(max(V, A), B); }

#include "Battle/LandClothChip.inl"
}
