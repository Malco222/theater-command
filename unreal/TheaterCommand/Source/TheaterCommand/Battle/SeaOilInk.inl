// THE INK OF OIL ON THE STAGE'S SEA (the row "seaoil", 25 December 2026): one text for two compilers, as Battle/SeaFoamInk.inl
// is. In the game it is the text of M_SeaOil's Custom node (Tools/build_content.py, build_sea_oil); in the cloud the C++ compiler
// takes the same lines (Tools/fleet_sea), so what is tested and drawn there is what the graphics chip runs. Hence only what both
// read alike: float, float2 to float4, the plain functions, no loops, one struct; FS_TEXTURE, FS_GIVEN, FS_READ and FS_OUT are
// each side's own.
//
// Fuel oil on the sea is known by three things: it is all but black where it lies thick; round that lies a sheen a thousandth as
// thick, which has no colour but kills the small waves, so that the water shows smooth and heavy, a dull mirror; and the wind
// draws it out in streaks. The picture read is FleetSwell::MakeLace's (red: a net whose shares are even; alpha: slow patches).

struct SeaOilFns
{
	float2 Two(float X, float Y) { return float2(X, Y); }
	float Ease(float A, float B, float X)
	{
		float T = saturate((X - A) / (B - A));
		return T * T * (3.0f - 2.0f * T);
	}
	float Share(float3 A, float3 B) { return A.x * B.x + A.y * B.y + A.z * B.z; }
	// How the water leans under one long wave: its way, 2 pi over its length, how steep, all of it less where a point of the
	// picture is too broad to show it.
	float2 Roll(float2 At, float Wx, float Wy, float K, float Lean, float Phase, float Now, float Most)
	{
		float How = Lean * saturate(1.6f - Most * K * 0.55f) * cos((At.x * Wx + At.y * Wy) * K - Now * sqrt(9.81f * K) + Phase);
		return Two(Wx * How, Wy * How);
	}

	// One point of the oil: the light it sends the eye, and how much of the sea under it that hides. At: metres on the sea, Gx and
	// Gy how it runs across the picture. Mark: thick oil, thin sheen, how long it has lain, how much of all of it. ToEye and
	// ToSun: unit ways, east, north and up. Wind: the way it blows (a unit way) and how hard (1: eight metres a second).
	// Mirrors: the sky the sea mirrors, Glare: the sun's light on it.
	float3 Lay(float2 At, float2 Gx, float2 Gy, float4 Mark, float3 ToEye, float3 ToSun, float3 Wind, float Now, float3 Mirrors, float3 Glare, FS_TEXTURE(Lace), FS_OUT(float) Hides)
	{
		float Most = max(max(sqrt(Gx.x * Gx.x + Gx.y * Gx.y), sqrt(Gy.x * Gy.x + Gy.y * Gy.y)), 1e-4f);
		// (the place along the wind and across it, drifting with the oil)
		float Down = At.x * Wind.x + At.y * Wind.y - 0.24f * Wind.z * Now, Over = At.y * Wind.x - At.x * Wind.y;
		float2 Dx = Two(Gx.x * Wind.x + Gx.y * Wind.y, Gx.y * Wind.x - Gx.x * Wind.y), Dy = Two(Gy.x * Wind.x + Gy.y * Wind.y, Gy.y * Wind.x - Gy.x * Wind.y);
		// (three sizes, none of which goes into another: broad patches, which pull the next two about; streaks down the wind; the tatters of
		// an edge)
		float4 Wide = FS_READ(Lace, Two(Down * 0.0019f + 0.13f, Over * 0.0043f), Two(Dx.x * 0.0019f, Dx.y * 0.0043f), Two(Dy.x * 0.0019f, Dy.y * 0.0043f));
		float2 Pulled = Two(Down + 90.0f * Wide.w, Over + 34.0f * Wide.w + 9.0f * Wide.x);
		float4 Drawn = FS_READ(Lace, Two(Pulled.x * 0.0047f, Pulled.y * 0.0171f), Two(Dx.x * 0.0047f, Dx.y * 0.0171f), Two(Dy.x * 0.0047f, Dy.y * 0.0171f));
		float4 Fine = FS_READ(Lace, Two(Pulled.x * 0.0233f + 0.31f, Pulled.y * 0.0790f), Two(Dx.x * 0.0233f, Dx.y * 0.0790f), Two(Dy.x * 0.0233f, Dy.y * 0.0790f));
		float Net = saturate((0.28f * Wide.w + 0.36f * Drawn.w + 0.18f * Drawn.x + 0.18f * Fine.w - 0.5f) * 1.9f + 0.5f);
		// (near the eye, clots and holes of a metre or two; no reading farther off, where they are too fine to show)
		float Close = saturate(1.4f - Most * 9.0f), Clots = 0.0f;
		FS_BRANCH if (Close > 0.0f)
		{
			float4 Clot = FS_READ(Lace, Two(Down * 0.173f + 0.21f * Fine.w, Over * 0.311f), Two(Dx.x * 0.173f, Dx.y * 0.311f), Two(Dy.x * 0.173f, Dy.y * 0.311f));
			Clots = (0.65f * Clot.x + 0.35f * Clot.w - 0.5f) * Close;
		}
		Net = saturate(Net + 0.30f * Clots);
		// What lies here: thick oil whole in its middle, torn to streaks as it goes; the sheen a little further out than it.
		float Black = Ease(Net - 0.10f, Net + 0.16f, saturate(Mark.x) * 1.12f - 0.06f) * saturate(Mark.w);
		float Sheen = Ease(0.8f * Net - 0.16f, 0.8f * Net + 0.18f, saturate(Mark.y) * 1.08f - 0.10f) * saturate(Mark.w);
		// The long waves go on under it; the short ones are gone. (no two alike: the broad patches pull them about)
		float2 Off = Two(At.x + 9.0f * Wide.w, At.y - 7.0f * Wide.x), Lean = Two(0.0f, 0.0f);
		float Cx = Wind.x, Cy = Wind.y;
		Lean = Lean + Roll(Off, Cx * 0.94f - Cy * 0.34f, Cy * 0.94f + Cx * 0.34f, 0.151f, 0.052f, 0.7f, Now, Most);
		Lean = Lean + Roll(Off, Cx * 0.97f + Cy * 0.24f, Cy * 0.97f - Cx * 0.24f, 0.243f, 0.050f, 2.1f, Now, Most);
		Lean = Lean + Roll(Off, Cx * 0.81f + Cy * 0.59f, Cy * 0.81f - Cx * 0.59f, 0.391f, 0.040f, 4.0f, Now, Most);
		Lean = Lean + Roll(Off, Cx * 0.77f - Cy * 0.64f, Cy * 0.77f + Cx * 0.64f, 0.617f, 0.034f, 5.2f, Now, Most);
		Lean = Lean + Roll(Off, Cx * 0.99f + Cy * 0.10f, Cy * 0.99f - Cx * 0.10f, 1.130f, 0.020f * (1.0f - 0.7f * Black), 1.3f, Now, Most);
		Lean = Lean * min(Wind.z, 1.5f);
		float3 Up = normalize(float3(-Lean.x, -Lean.y, 1.0f));
		float Meets = saturate(Share(Up, ToEye));
		// (how much of the sky it gives back: a smooth face, more of it the lower one looks over it; thick oil duller)
		float Low = 1.0f - Meets, Low5 = Low * Low * Low * Low * Low;
		float3 Back = Up * (2.0f * Share(Up, ToEye)) - ToEye;
		float High = lerp(1.12f, 0.62f, saturate(Back.z * 1.6f));
		float3 Above = float3(Mirrors.x * 0.86f, Mirrors.y * 0.98f, Mirrors.z * 1.02f) * High, Murk = float3(Mirrors.x * 0.84f, Mirrors.y * 0.94f, Mirrors.z * 0.90f) * High;
		float Clear = 0.020f + 0.33f * Low5, Dull = 0.016f + 0.19f * Low5;
		// (the sun on it: a narrow glint off the sheen, a broad dull one off the oil)
		float3 Half = normalize(ToEye + ToSun);
		float Faces = saturate(Share(Up, Half)), Broad = pow(Faces, 90.0f) * 0.15f, Narrow = pow(Faces, 900.0f) * 0.55f;
		float Day = 0.3f * Mirrors.x + 0.6f * Mirrors.y + 0.1f * Mirrors.z;
		// (thick oil: black, brown where it thins out; the sheen: the sea's own dark, with a breath of colour in it near the eye)
		float Thinner = 1.0f - saturate(Black * 1.25f);
		float3 Tar = (float3(0.0045f, 0.0040f, 0.0038f) + float3(0.0255f, 0.0160f, 0.0072f) * Thinner) * Day + Murk * Dull + Glare * (Broad + 0.25f * Narrow);
		float Film = (Net + 0.35f * Fine.w) * 17.0f, Tint = 0.10f * saturate(1.0f - Most * 1.5f) * Clear;
		float3 Calm = Above * Clear + float3(0.007f, 0.014f, 0.017f) * Day + Glare * (0.3f * Broad + Narrow) + float3(Mirrors.x * cos(Film), Mirrors.y * cos(Film - 2.1f), Mirrors.z * cos(Film - 4.2f)) * Tint;
		float Oil = Black * 0.97f, Under = Sheen * 0.80f * (1.0f - Oil);
		Hides = Oil + Under;
		return (Tar * Oil + Calm * Under) * (1.0f / max(Hides, 1e-3f));
	}
};
