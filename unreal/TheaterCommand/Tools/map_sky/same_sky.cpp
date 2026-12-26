// One of the map's weather nodes as the shader's text has it (build_content.py's _map_sky_text), worked out as C++ at many points, with
// what each asks of the chip: same_sky.py writes the text to TEXT_FILE, with the node's own inputs before it, and builds this.
#include <cmath>
#include <algorithm>

namespace
{
	long long Sums = 0, Reads = 0;

	/** A number that counts what is done with it, and knows how far it moves to the next point of the screen, across and down, as long
	 *  as it is only handed on. (A sum forgets it: the text may ask only for the slopes of what it was given.) */
	struct FCounted
	{
		float V = 0.0f, Across = NAN, Down = NAN;
		FCounted() = default;
		FCounted(float A) : V(A) {}
		FCounted(double A) : V(static_cast<float>(A)) {}
		FCounted(int A) : V(static_cast<float>(A)) {}
	};
	FCounted operator+(FCounted A, FCounted B) { ++Sums; return A.V + B.V; }
	FCounted operator-(FCounted A, FCounted B) { ++Sums; return A.V - B.V; }
	FCounted operator*(FCounted A, FCounted B) { ++Sums; return A.V * B.V; }
	FCounted operator/(FCounted A, FCounted B) { return A.V / B.V; } // (of the text's own numbers alone: one number by the time the chip has it)
	bool operator>(FCounted A, FCounted B) { ++Sums; return A.V > B.V; }
}

#define float FCounted
struct float2 { float x, y; float2() = default; float2(float X, float Y) : x(X), y(Y) {} };
struct float3 { float x, y, z; float3() = default; float3(float X, float Y, float Z) : x(X), y(Y), z(Z) {} };
struct float4 { float x, y, z, w; float4() = default; float4(float X, float Y, float Z, float W) : x(X), y(Y), z(Z), w(W) {} };
inline float2 operator*(float2 A, float S) { return float2(A.x * S, A.y * S); }
inline float3 operator+(float3 A, float3 B) { return float3(A.x + B.x, A.y + B.y, A.z + B.z); }
inline float3 operator-(float3 A, float3 B) { return float3(A.x - B.x, A.y - B.y, A.z - B.z); }
inline float3 operator*(float3 A, float S) { return float3(A.x * S, A.y * S, A.z * S); }
inline float2 ddx(float2 A) { Sums += 2; return float2(A.x.Across, A.y.Across); }
inline float2 ddy(float2 A) { Sums += 2; return float2(A.x.Down, A.y.Down); }
inline float exp2(float A) { return std::exp2(A.V); } // (of the picture's own number: worked out once for all points)

struct SamplerState {};
/** The picture of shapes: whole waves, so that it goes round, each fainter the more of it a point of the screen covers. */
struct Texture2D
{
	float4 SampleGrad(SamplerState, float2 Uv, float2 Gx, float2 Gy) const
	{
		++Reads;
		auto Wave = [&](double A, double B, double C)
		{
			const double Pi = 3.14159265358979323846, Far = std::fabs(A * Gx.x.V + B * Gx.y.V) + 2.0 * std::fabs(A * Gy.x.V + B * Gy.y.V);
			return float(0.5 + 0.5 * std::sin(2.0 * Pi * (A * Uv.x.V + B * Uv.y.V) + C) / (1.0 + 20.0 * Far));
		};
		return float4(Wave(1, 1, 0.3), Wave(2, -1, 1.1), Wave(1, 3, 2.2), Wave(3, 2, 4.0));
	}
};
struct FView
{
	float MaterialTextureMipBias;
	struct { float2 zw; } ViewSizeAndInvSize;
};
static FView View;
#include TEXT_FILE
#undef float

/** What the picture has of its own: how much sharper than its size the pictures are read, and a point's share of the screen. */
extern "C" void Told(double Bias, double Across, double Down)
{
	View.MaterialTextureMipBias = Bias;
	View.ViewSizeAndInvSize.zw = float2(Across, Down);
}

/** At so many points: what the node is given (its inputs one after another; an input that has slopes, "SkyEye", with its own of the two
 *  next points after it), what it answers, and what it asked of the chip in all. */
extern "C" void Points(int Many, int Wide, const double* In, double* Out, long long* Asked)
{
	Sums = Reads = 0;
	for (int I = 0; I < Many; ++I)
	{
		const float3 Made = Node(In + static_cast<long long>(I) * Wide);
		Out[3 * I] = Made.x.V;
		Out[3 * I + 1] = Made.y.V;
		Out[3 * I + 2] = Made.z.V;
	}
	Asked[0] = Sums;
	Asked[1] = Reads;
}
