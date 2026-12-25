#pragma once
// Stand-ins for the shader's types and calls, so that Battle/ShipGritInk.inl compiles as C++ (Tools/ship_grit).
#include <algorithm>
#include <cmath>

namespace Chip
{
	struct float3 { float x = 0, y = 0, z = 0; float3() = default; float3(float X, float Y, float Z) : x(X), y(Y), z(Z) {} };
	inline float3 operator+(float3 a, float3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
	inline float3 operator-(float3 a, float3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
	inline float3 operator*(float3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
	inline float3 operator/(float3 a, float s) { return { a.x / s, a.y / s, a.z / s }; }
	struct float2 { float x = 0, y = 0; };
	struct float4 { union { float3 xyz; struct { float x, y, z; }; }; float w; float4() : xyz(), w(0) {} };
	inline float saturate(float x) { return std::min(std::max(x, 0.0f), 1.0f); }
	inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
	inline float max(float a, float b) { return a > b ? a : b; }
	inline float min(float a, float b) { return a < b ? a : b; }
	inline float sin(float x) { return std::sin(x); }
	inline float cos(float x) { return std::cos(x); }
	inline float abs(float x) { return std::fabs(x); }
	inline float floor(float x) { return std::floor(x); }
	inline float sqrt(float x) { return std::sqrt(x); }
	inline float clamp(float x, float a, float b) { return std::min(std::max(x, a), b); }
	inline float3 max(float3 a, float s) { return { max(a.x, s), max(a.y, s), max(a.z, s) }; }
	inline float3 pow(float3 a, float s) { return { std::pow(a.x, s), std::pow(a.y, s), std::pow(a.z, s) }; }
	inline float3 operator*(float3 a, float3 b) { return { a.x * b.x, a.y * b.y, a.z * b.z }; }
	inline float3 sqrt(float3 a) { return { std::sqrt(a.x), std::sqrt(a.y), std::sqrt(a.z) }; }
	inline float length(float3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
	/** (how much a value changes from one point of the picture to the next: only for ink_check.py, which draws nothing) */
	inline float3 ddx(float3) { return { 1.0f, 0.0f, 0.0f }; }
	inline float3 ddy(float3) { return { 0.0f, 1.0f, 0.0f }; }

#ifndef SHIP_GRIT_WORDS_ONLY // (ink_check.py brings the ink with it, as the material has it)
#define SG_OUT(Type) Type&
#include "Battle/ShipGritInk.inl"
#include "Battle/ShipPlateInk.inl"
#include "Battle/ShipSeaInk.inl"
#undef SG_OUT
#endif
}
