// What a dot of a high bomber's trail looks like (AIR-SCENE.md item 181; Battle/AirVapour lays the ribbons).
//
// ONE TEXT, TWO COMPILERS, as Battle/AirSkyChip.inl: read as it stands by Tools/build_content.py into M_AirVapour's
// Custom nodes (HLSL), and included by the cloud's drawings and test (Tools/air_show/air_vapour_chip.h, C++). So it
// keeps to what the two share: floats written with an f, no swizzles but .x .y .z .w, no vector ?:, no references, no
// out parameters, no preprocessor lines, every helper defined before it is used. Keep it so.
//
// A ribbon is a flat strip turned to the eye, drawn as the round string of ice it stands for: its thickness across is a
// round thing's, its light is a round thing's (the side toward the sun bright, the other in the sky's blue), and as it
// ages the lumps of the sheet (AirVapour::MakeSheet) eat into it from its edges.
//
//   Ribbon: x across (-1 to 1), y along (sheet lengths), z how much ice the eye looks through at the middle, w its age 0 to 1
//   Light:  x the sun along the ribbon's side, y toward the eye, z along its way, w how much light it throws forward to the eye
//   the sheet: x the lumps, y the fine threads, z and w how the lumps lean, across and along (0.5 is level)

struct FVapourLook
{
	float3 Colour;
	float Alpha;
};

struct FVapourChip
{
	float Pad;

	float Clamp01(float V)
	{
		return clamp(V, 0.0f, 1.0f);
	}

	float Smooth(float A, float B, float V)
	{
		float T = clamp((V - A) / (B - A), 0.0f, 1.0f);
		return T * T * (3.0f - 2.0f * T);
	}

	// Where on the sheet the big lumps are read (x, y) and the small ones (z, w).
	float4 Places(float4 Ribbon)
	{
		return float4(Ribbon.x * 0.21f + 0.5f, Ribbon.y, Ribbon.x * 0.47f + 0.13f, Ribbon.y * 3.0f + 0.37f);
	}

	FVapourLook Look(float4 Ribbon, float4 Light, float4 Big, float4 Small, float3 Sun, float3 Sky)
	{
		float Old = Clamp01(Ribbon.w);
		float Torn = Smooth(0.03f, 0.55f, Old);
		float Lumps = Big.x * 0.68f + Small.x * 0.32f;
		// (its edge wanders in and out by the lumps: a little while it is young, a great deal when it is old)
		float Reach = 1.0f - (0.16f + 0.42f * Torn) * (1.0f - Lumps);
		float Off = abs(Ribbon.x) / max(Reach, 0.05f);
		float Round = max(0.0f, 1.0f - Off * Off);
		float Body = Round * sqrt(max(Round, 0.0001f));
		Body = Body * (1.0f + (Lumps * 2.3f - 1.25f) * (0.30f + 0.70f * Torn));
		Body = Body * (1.0f + (Small.y - 0.5f) * 0.5f);
		float Ice = Ribbon.z * max(0.0f, Body) * 1.9f;
		float Alpha = 1.0f - exp(-Ice);
		// (the round face's lean at this dot, and the lumps' own)
		float Across = clamp(Ribbon.x / max(Reach, 0.05f), -1.0f, 1.0f);
		float Out = sqrt(max(0.0f, 1.0f - Across * Across));
		float Rough = 0.9f + 1.2f * Torn;
		float LeanU = ((Big.z - 0.5f) * 1.2f + (Small.z - 0.5f) * 0.8f) * Rough;
		float LeanV = ((Big.w - 0.5f) * 1.2f + (Small.w - 0.5f) * 0.8f) * Rough;
		float Face = Light.x * (Across + LeanU) + Light.y * Out + Light.z * LeanV;
		// (light goes in and comes out all round: never black on the far side, softer still where it is thin)
		// (but its shaded side is the sky's blue, so that a field of them close to the eye is ropes and not a sheet)
		float Lit = Clamp01(0.20f + 0.80f * Face);
		Lit = Lit + (0.55f - Lit) * 0.5f * (1.0f - Alpha);
		float Through = Light.w * (1.0f - 0.65f * Alpha);
		// (and where two ropes meet each keeps the light from the other)
		float Crease = 0.66f + 0.34f * Out;
		float3 Colour = Sun * ((0.06f + 0.94f * Lit) * (0.80f + 0.30f * Lumps) + Through) + Sky * (0.75f + 0.55f * Lumps);
		Colour = Colour * (Crease + (1.0f - Crease) * (1.0f - Alpha));
		FVapourLook Shown;
		Shown.Colour = Colour;
		Shown.Alpha = Alpha;
		return Shown;
	}
};
