// The men dressed in cloth, bent and coloured on the graphics chip (release 2, the row "clothmen"; Battle/LandCloth.h).
//
// ONE TEXT, TWO COMPILERS, as Battle/AirSkyChip.inl: read as it stands by Tools/build_content.py into M_LandCloth's and
// M_LandClothFar's Custom nodes (HLSL), and included by the cloud test (Tools/land_show/land_cloth_test.cpp, C++, which
// checks a bent point against LandMen's own bones). So: floats written with an f, no swizzles but .x .y .z .w, no vector
// ?:, no references, no out parameters, no preprocessor lines, every helper before its use.
//
// His bones (Battle/LandClothPack.h): a line of the "Bones" picture a man, in two halves, the pose he comes from and the
// one he goes to; in each, three texels a bone: the rows of its frame in his own axes (x forward, y right, z up), the
// fourth number the shift in metres.

struct FLandClothBent
{
	float3 At;
	float3 Facing;
};

struct FLandCloth
{
	float Pad;

	float3 Mix3(float3 A, float3 B, float W)
	{
		return A + (B - A) * W;
	}

	float4 Mix4(float4 A, float4 B, float W)
	{
		return A + (B - A) * W;
	}

	float Clamp01(float V)
	{
		return clamp(V, 0.0f, 1.0f);
	}

	// A point's frame row: its two bones by the second's share, then the two poses by how far he has gone.
	float4 Row(float4 FromA, float4 FromB, float4 ToA, float4 ToB, float Share, float Gone)
	{
		return Mix4(Mix4(FromA, FromB, Share), Mix4(ToA, ToB, Share), Gone);
	}

	// A point (metres) and its facing taken by a frame.
	FLandClothBent Bend(float3 At, float3 Facing, float4 R0, float4 R1, float4 R2)
	{
		FLandClothBent Out;
		Out.At = float3(R0.x * At.x + R0.y * At.y + R0.z * At.z + R0.w, R1.x * At.x + R1.y * At.y + R1.z * At.z + R1.w,
			R2.x * At.x + R2.y * At.y + R2.z * At.z + R2.w);
		Out.Facing = float3(R0.x * Facing.x + R0.y * Facing.y + R0.z * Facing.z, R1.x * Facing.x + R1.y * Facing.y + R1.z * Facing.z,
			R2.x * Facing.x + R2.y * Facing.y + R2.z * Facing.z);
		return Out;
	}

	// Whether he has this piece of kit on: its number, 255 for what he always wears; Mask, a bit a piece.
	float Worn(float Kit, float Mask)
	{
		if (Kit > 254.0f)
		{
			return 1.0f;
		}
		float Down = floor(Mask / exp2(floor(Kit + 0.5f)));
		float Odd = Down - 2.0f * floor(Down * 0.5f);
		if (Odd > 0.5f)
		{
			return 1.0f;
		}
		return 0.0f;
	}

	// Three shares of 0 to 2 packed in one whole number under 2^24.
	float3 Tone(float Packed)
	{
		float R = floor(Packed / 65536.0f);
		float G = floor((Packed - R * 65536.0f) / 256.0f);
		float B = Packed - R * 65536.0f - G * 256.0f;
		return float3(R / 127.0f, G / 127.0f, B / 127.0f);
	}

	// A point's own colour, made linear: the mesh's (sRGB) by its kind (its alpha: 0 as painted, a half cloth, 1 skin).
	float3 Paint(float4 Mesh, float ClothTone, float SkinTone)
	{
		float3 T = float3(1.0f, 1.0f, 1.0f);
		if (Mesh.w > 0.75f)
		{
			T = Tone(SkinTone);
		}
		else if (Mesh.w > 0.25f)
		{
			T = Tone(ClothTone);
		}
		return float3(pow(Clamp01(Mesh.x * T.x), 2.2f), pow(Clamp01(Mesh.y * T.y), 2.2f), pow(Clamp01(Mesh.z * T.z), 2.2f));
	}

	// The cloth as it has been worn: Wear is the picture's (or the far mesh's) tone (half of twice), where the sun fades
	// it, where dirt gathers, its roughness; Bleach and Dirt his own; Soil the field's; Sky how open the place is.
	float4 Worked(float3 Colour, float4 Wear, float Bleach, float Dirt, float3 Soil, float Rain, float Snow, float Sky, float Up)
	{
		float3 C = Colour;
		float Grey = C.x * 0.3f + C.y * 0.55f + C.z * 0.15f;
		float3 Faded = Mix3(C, float3(Grey, Grey, Grey), 0.45f) * 1.35f + float3(0.022f, 0.022f, 0.022f);
		C = Mix3(C, Faded, Clamp01(Wear.y * Bleach));
		C = Mix3(C, Soil, Clamp01(Wear.z * Dirt));
		float Light = Wear.x * 2.0f;
		C = C * (Light * Light);
		float Rough = Wear.w;
		float Wet = Clamp01(Rain) * (0.45f + 0.55f * Clamp01(Sky));
		C = C * (1.0f - 0.38f * Wet);
		Rough = Rough + (0.46f - Rough) * 0.55f * Wet;
		// Snow that falls on him: on what lies flat (shoulders, the pack's top, a man's back as he lies), and torn, for he
		// moves and it shakes off the ridges of his cloth: the wear's own mottle, where dirt keeps, breaks it. (Whole, it
		// was a sheet of gray satin over his back and legs: the land testers' LOOKS6-6, 26 December.)
		float Flat = Clamp01((Up - 0.48f) * 2.0f);
		float Holds = 0.80f * Flat * Flat * (3.0f - 2.0f * Flat) - 0.12f - 0.85f * Clamp01(Wear.z * 4.0f);
		float Lies = Clamp01(Holds * 2.4f + 0.42f);
		Lies = Clamp01(Snow) * Clamp01(Sky * 1.6f - 0.35f) * Lies * Lies * (3.0f - 2.0f * Lies) * Clamp01(Flat * 6.0f);
		C = Mix3(C, float3(0.80f, 0.84f, 0.90f), 0.82f * Lies);
		Rough = Rough + (0.8f - Rough) * Lies;
		return float4(C.x, C.y, C.z, clamp(Rough, 0.2f, 1.0f));
	}

	// The facing with the picture's relief and the weave's laid on it, from how the point and its place on the picture
	// change to the next pixel across and down (no tangents kept on the mesh).
	float3 Relief(float3 N, float3 AcrossAt, float3 DownAt, float2 AcrossUv, float2 DownUv, float2 Lean)
	{
		float3 PerDown = cross(DownAt, N);
		float3 PerAcross = cross(N, AcrossAt);
		float3 Tu = PerDown * AcrossUv.x + PerAcross * DownUv.x;
		float3 Tv = PerDown * AcrossUv.y + PerAcross * DownUv.y;
		float Most = max(dot(Tu, Tu), dot(Tv, Tv));
		if (Most <= 1e-20f)
		{
			return N;
		}
		float By = 1.0f / sqrt(Most);
		if (dot(cross(AcrossAt, DownAt), N) < 0.0f)
		{
			By = -By;
		}
		float High = sqrt(max(1.0f - Lean.x * Lean.x - Lean.y * Lean.y, 0.03f));
		float3 Out = Tu * (Lean.x * By) + Tv * (Lean.y * By) + N * High;
		return Out / sqrt(max(dot(Out, Out), 1e-12f));
	}
};
