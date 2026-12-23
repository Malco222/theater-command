// THE FLEET SEA ON THE CHIP (Brian, 23 December 2026: "lets make the water more real"): the one text that the material
// M_FleetSea's Custom nodes hold (Tools/build_content.py, build_fleet_sea) and that the cloud's picture maker
// (Tools/fleet_sea/look.cpp) compiles as C++ through stand-ins for the shader's types, so that the sea seen in the cloud's
// pictures is the sea the Mac draws. The common part of C++ and HLSL only: float to float4 by name (.x, no .xyz), int,
// the plain functions, fixed loops, one struct. Textures are read through FS_READ and FS_READ_AT, which each side defines.
//
// Places are metres round the point of the still sea under the eye, x east, y north, z up ("local"); the material turns
// them into the engine's own. The numbers a frame needs (Battle/FleetSea.cpp sets them, FleetSeaNumbers.h names them):
//   Fan0    left (radians), span, near, scale        Fan1    grow, rows, columns, the eye's height
//   Turn0   the eye's place in band 0 and band 1's squares (0 to 1, two each)     Turn1  bands 2 and 3
//   Per0, Per1  the way each band's square lies, over its length: (cos, sin) of bands 0 and 1, then 2 and 3
//   Cells   each band's metres a point
//   Foam    where foam first shows and lies whole (the squeeze), streaks' strength, the lace's 1 / size
//   Slope   the slopes' square under an e-fold of wave length, the shortest wave, how many e-folds, the finest ripples' own
//   Wind    the way the waves run (east, north), the streaks' 1 / length, the slow patches' 1 / size
//   Sky     the sky's light low over the sea, and how fast it falls off with height (1 / radians)
//   High    the sky's light higher up, and the reflection's strength
//   Deep    the water's own colour, and the light through a crest's strength
//   Haze    how much of the sky the far sea takes, 1 / the distance it takes it over, its sharpness, the sun's bearing's use
//   Sun     toward the sun (east, north, up), its light through the water
//   Win0, Win1  a wake window: its middle from the eye (east, north), 1 / its size, 1 if it is on
//   Lift    1 / the height at which a crest is thin, then a point of window 0 and of window 1 (metres)
struct FleetSeaFns
{
	float2 Two(float X, float Y) { return float2(X, Y); }
	float Square(float X) { return X * X; }
	float Ease(float A, float B, float X)
	{
		float T = saturate((X - A) / (B - A));
		return T * T * (3.0f - 2.0f * T);
	}

	// ---- The points of the sheet.

	// (how far along the fan's growth a row lies: FleetSwell::Fan)
	float RowOf(float V)
	{
		float V4 = V * V * V * V;
		return 0.6f * V + 0.4f * V4 * V4;
	}
	// (where a point of the fan lies on the still sea; Uv: its column and row, 0 to 1)
	float2 Rest(float2 Uv, float4 Fan0, float4 Fan1)
	{
		float Way = Fan0.x + Fan0.y * Uv.x;
		float Out = Fan0.z + Fan0.w * (exp(Fan1.x * RowOf(Uv.y)) - 1.0f);
		return Two(cos(Way) * Out, sin(Way) * Out);
	}
	// (how far apart the fan's points lie there: what is finer than that it cannot draw)
	float Apart(float2 Uv, float4 Fan0, float4 Fan1)
	{
		float Rise = Fan0.w * exp(Fan1.x * RowOf(Uv.y));
		float Out = Fan0.z + Rise - Fan0.w;
		float V2 = Uv.y * Uv.y;
		return max(Rise * Fan1.x * (0.6f + 3.2f * V2 * V2 * V2 * Uv.y) / Fan1.y, Out * Fan0.y / Fan1.z);
	}
	float LevelOf(float Apart1, float Cell) { return max(log2(max(Apart1, 1e-4f) / Cell), 0.0f); }

	// (a place, or a step, in a band's own square)
	float2 Laid(float2 At, float Cos, float Sin) { return Two(At.x * Cos + At.y * Sin, At.y * Cos - At.x * Sin); }

	// (the waves' push at a place: east, north and up)
	float3 Push(float2 At, float Apart1, float4 Turn0, float4 Turn1, float4 Per0, float4 Per1, float4 Cells, FS_TEXTURES4(P))
	{
		float4 A = FS_READ_AT(P0, Two(Turn0.x, Turn0.y) + Laid(At, Per0.x, Per0.y), LevelOf(Apart1, Cells.x));
		float4 B = FS_READ_AT(P1, Two(Turn0.z, Turn0.w) + Laid(At, Per0.z, Per0.w), LevelOf(Apart1, Cells.y));
		float4 C = FS_READ_AT(P2, Two(Turn1.x, Turn1.y) + Laid(At, Per1.x, Per1.y), LevelOf(Apart1, Cells.z));
		float4 D = FS_READ_AT(P3, Two(Turn1.z, Turn1.w) + Laid(At, Per1.z, Per1.w), LevelOf(Apart1, Cells.w));
		return float3(A.x + B.x + C.x + D.x, A.y + B.y + C.y + D.y, A.z + B.z + C.z + D.z);
	}

	// ---- The ships' wakes: two square windows laid on the sea, one in the other.

	float2 WinUv(float2 At, float4 Win) { return Two((At.x - Win.x) * Win.z + 0.5f, (At.y - Win.y) * Win.z + 0.5f); }
	// (1 well inside a window, 0 at its edge and beyond)
	float WinIn(float2 Uv, float4 Win)
	{
		float Edge = 0.5f - max(abs(Uv.x - 0.5f), abs(Uv.y - 0.5f));
		return Win.w * saturate(Edge * 16.0f);
	}

	// (how high the wakes stand at a place, for the points of the sheet)
	float Heaped(float2 At, float Apart1, float4 Win0, float4 Win1, float4 Lift, FS_TEXTURE(Shape0), FS_TEXTURE(Shape1))
	{
		float2 Uv0 = WinUv(At, Win0), Uv1 = WinUv(At, Win1);
		float In0 = WinIn(Uv0, Win0), In1 = WinIn(Uv1, Win1) * (1.0f - In0);
		return FS_READ_AT(Shape0, Uv0, LevelOf(Apart1, Lift.y)).z * In0 + FS_READ_AT(Shape1, Uv1, LevelOf(Apart1, Lift.z)).z * In1;
	}

	// ---- The sea's light.

	// (the sky low over the sea falls off to the sky higher up)
	float3 SkyAt(float Up, float4 Sky, float4 High)
	{
		float T = exp(-max(Up, 0.0f) * Sky.w);
		return float3(High.x + (Sky.x - High.x) * T, High.y + (Sky.y - High.y) * T, High.z + (Sky.z - High.z) * T);
	}
	// (how much of the sky the far sea has taken on: none near by, nearly all at the horizon, so that no hard line stands there)
	float Hazed(float Off, float4 Haze) { return Haze.x * (1.0f - exp(-pow(max(Off, 0.0f) * Haze.y, Haze.z))); }

	// (foam where it takes Level of the lace's picture to show: crisp near by, its mean where the lace is finer than a point)
	float Broken(float Much, float Level, float Soft) { return saturate((Much - Level) / Soft + 0.5f) * saturate(Much * 12.0f); }

	// ---- A point of the picture.

	// What the water is there. At: its place on the still sea, before the waves pushed it, with how it runs across the
	// picture (Gx a point to the right, Gy a point down). Stands: where it stands now, which the ships' marks go by. ToEye: the way to the eye, Off: how far it is (metres).
	// Out: Base the paint the lamps light, Glow the light it gives itself (the sky mirrored, the light through a crest, the
	// haze), Facing its face, Finish its roughness and its specular share, Said the foam and the haze (for the tests).
	void Water(float2 At, float2 Stands, float2 Gx, float2 Gy, float3 ToEye, float Off,
		float4 Turn0, float4 Turn1, float4 Per0, float4 Per1, float4 Foam, float4 Slope, float4 Wind, float4 Sky, float4 High, float4 Deep, float4 Haze, float4 Sun,
		float4 Win0, float4 Win1, float4 Lift, FS_TEXTURES4(L), FS_TEXTURE(Lace), FS_TEXTURE(Mark0), FS_TEXTURE(Mark1), FS_TEXTURE(Shape0), FS_TEXTURE(Shape1),
		FS_OUT(float3) Base, FS_OUT(float3) Glow, FS_OUT(float3) Facing, FS_OUT(float2) Finish, FS_OUT(float2) Said)
	{
		// How much water the point covers: the longer way (along the line of sight, far off) and the shorter.
		float LongX = sqrt(Gx.x * Gx.x + Gx.y * Gx.y), LongY = sqrt(Gy.x * Gy.x + Gy.y * Gy.y);
		float Most = max(max(LongX, LongY), 1e-4f), Least = max(min(LongX, LongY), 1e-4f);
		// The wakes.
		float2 Uv0 = WinUv(Stands, Win0), Uv1 = WinUv(Stands, Win1);
		float In0 = WinIn(Uv0, Win0), In1 = WinIn(Uv1, Win1) * (1.0f - In0);
		float4 Mark = FS_READ(Mark0, Uv0, Gx * Win0.z, Gy * Win0.z) * In0 + FS_READ(Mark1, Uv1, Gx * Win1.z, Gy * Win1.z) * In1;
		float4 Shape = FS_READ(Shape0, Uv0, Gx * Win0.z, Gy * Win0.z) * In0 + FS_READ(Shape1, Uv1, Gx * Win1.z, Gy * Win1.z) * In1;
		// The waves: their slopes, how squeezed the water is, how high it stands.
		float4 A = FS_READ(L0, Two(Turn0.x, Turn0.y) + Laid(At, Per0.x, Per0.y), Laid(Gx, Per0.x, Per0.y), Laid(Gy, Per0.x, Per0.y));
		float4 B = FS_READ(L1, Two(Turn0.z, Turn0.w) + Laid(At, Per0.z, Per0.w), Laid(Gx, Per0.z, Per0.w), Laid(Gy, Per0.z, Per0.w));
		float4 C = FS_READ(L2, Two(Turn1.x, Turn1.y) + Laid(At, Per1.x, Per1.y), Laid(Gx, Per1.x, Per1.y), Laid(Gy, Per1.x, Per1.y));
		float4 D = FS_READ(L3, Two(Turn1.z, Turn1.w) + Laid(At, Per1.z, Per1.w), Laid(Gx, Per1.z, Per1.w), Laid(Gy, Per1.z, Per1.w));
		float Smooth = saturate(Mark.z);
		float ChopLeft = 1.0f - 0.55f * Smooth, RippleLeft = 1.0f - 0.9f * Smooth;
		float Sx = A.x + B.x + C.x * ChopLeft + D.x * RippleLeft + Shape.x;
		float Sy = A.y + B.y + C.y * ChopLeft + D.y * RippleLeft + Shape.y;
		float Squeeze = 1.0f + (A.z - 1.0f) + (B.z - 1.0f) + (C.z - 1.0f) * ChopLeft + (D.z - 1.0f) * (0.35f * RippleLeft);
		float Up = A.w + B.w + C.w + Shape.z;

		// The wind's slow patches: the ripples lie thicker in one than in the next.
		float4 Patch = FS_READ(Lace, At * Wind.w, Gx * Wind.w, Gy * Wind.w);
		float4 Patch2 = FS_READ(Lace, float2(At.y * 0.37f + At.x * 0.11f, At.y * 0.11f - At.x * 0.37f) * Wind.w, float2(Gx.y, -Gx.x) * (0.386f * Wind.w), float2(Gy.y, -Gy.x) * (0.386f * Wind.w));
		float Gust = (Patch.w + Patch2.w) - 1.0f; // -1 to 1, about 0
		float Rippled = saturate(1.0f + 0.55f * Gust) * RippleLeft;

		// What is too fine to draw here roughens the water instead: the slopes' square is shared evenly over the wave lengths.
		float Finer = 2.6f * sqrt(Most * max(Least, Most * 0.06f));
		float Lost = Slope.x * clamp(log(max(Finer, Slope.y) / Slope.y), 0.0f, Slope.z) + Slope.w;
		Lost = Lost * (0.55f + 0.45f * Rippled);

		float Level = max(1.0f / sqrt(1.0f + Sx * Sx + Sy * Sy), 1e-3f);
		float3 N = float3(-Sx * Level, -Sy * Level, Level);

		// A face turned from the eye is not seen: another, tilted the eye's way, stands before it.
		float Low = saturate(ToEye.z);
		float Seen = N.x * ToEye.x + N.y * ToEye.y + N.z * ToEye.z;
		float Rough = sqrt(Lost);
		float Short = 0.30f * Rough * (1.0f - Low) - Seen;
		N = normalize(N + ToEye * (0.5f * (Short + sqrt(Short * Short + 0.012f))));
		Seen = max(N.x * ToEye.x + N.y * ToEye.y + N.z * ToEye.z, 0.02f);

		// The mirror: how much of the sky a rough face gives back (Bruneton, Neyret and Holzschuch 2010, off a field of slopes),
		// and from how high in the sky, the faces too fine to draw leaning the eye's way when it looks low.
		float Mirror = 0.02f + 0.98f * pow(1.0f - Seen, 5.0f * exp(-2.69f * Rough)) / (1.0f + 22.7f * pow(Rough, 1.5f));
		float Back = 2.0f * Seen * N.z - ToEye.z; // (how far up the mirrored way points)
		float Rise = asin(clamp(Back, -1.0f, 1.0f));
		Rise = abs(Rise) + 1.15f * Rough * (1.0f - 0.7f * Low);
		float3 Reflected = SkyAt(Rise, Sky, High) * (Mirror * High.w);

		// The foam: where the crests are pressed together, and what they leave behind them; the ships' own over it.
		float Far = saturate(Most * 0.62f - 0.30f);
		float2 LaceAt = At * Foam.w;
		float4 Lc = FS_READ(Lace, LaceAt, Gx * Foam.w, Gy * Foam.w);
		float4 Ls = FS_READ(Lace, float2(LaceAt.y * 2.7f + 0.31f, 0.17f - LaceAt.x * 2.7f), float2(Gx.y, -Gx.x) * (2.7f * Foam.w), float2(Gy.y, -Gy.x) * (2.7f * Foam.w));
		float Net = Lc.x * 0.62f + Ls.x * 0.38f;
		float Crest = saturate((Foam.x - Squeeze) / max(Foam.x - Foam.y, 1e-3f)) * (1.0f - 0.8f * Smooth);
		// (the wind's long streaks, thin and dull, where it blows)
		float2 Along = Two(Wind.x * Wind.z, Wind.y * Wind.z);
		float Streaks = FS_READ(Lace, Laid(At, Along.x, Along.y), Laid(Gx, Along.x, Along.y), Laid(Gy, Along.x, Along.y)).z;
		Streaks = Ease(0.80f, 1.0f, Streaks) * Foam.z * saturate(0.6f + Gust) * (1.0f - Smooth);
		float Much = 1.0f - (1.0f - Crest) * (1.0f - Streaks * 0.5f) * (1.0f - saturate(Mark.y));
		// (thin foam is a net with the water showing through it, thick foam a sheet)
		float White = lerp(Ease(0.10f + 0.62f * Net, 0.42f + 0.62f * Net, Much) * (0.35f + 0.65f * Much), Much * Much * (0.9f - 0.1f * Much), Far);
		// (fresh from a bow or a screw it is thick: only its edge is torn)
		float Thick = saturate(Mark.x);
		White = max(White, lerp(Ease(0.0f, 0.30f, Thick * 1.40f - 0.55f * Net - 0.12f * Lc.y), Thick, Far));
		float Bright = lerp(0.62f + 0.38f * Lc.y, 0.86f, Far) * lerp(0.70f, 1.0f, saturate(Much * 1.1f + Thick));

		// The water's own light: dark, greener where the air the foam drove down still hangs in it, and where a crest stands
		// thin between the eye and the light.
		float Bubbles = saturate(max(Much * 0.8f, saturate(Mark.x * 1.2f + Mark.y * 0.7f)));
		float3 Own = float3(Deep.x + 0.016f * Bubbles, Deep.y + 0.050f * Bubbles, Deep.z + 0.048f * Bubbles);
		float Against = saturate(-(ToEye.x * Sun.x + ToEye.y * Sun.y) * 0.75f + 0.25f);
		float Thin = saturate(Up * Lift.x + 0.15f) * saturate(1.0f - N.z + 0.25f) * (0.25f + 0.75f * Against * Against) * Deep.w * (1.0f - White);
		float3 Through = float3(0.010f, 0.060f, 0.052f) * (Thin * Sun.w);
		float Oil = saturate(Mark.w);
		Own = Own * (1.0f - 0.7f * Oil);

		float Hz = Hazed(Off, Haze);
		float Clear = 1.0f - Hz;
		float3 Froth = float3(0.50f, 0.53f, 0.54f) * Bright;
		Base = (Own + (Froth - Own) * White) * Clear;
		Glow = (Reflected + Through) * ((1.0f - White) * Clear) + float3(Sky.x, Sky.y, Sky.z) * Hz;
		// (foam lies on the wave: flatter than the ripples under it, lit as a rough cloth is)
		float Flat = 0.45f * White;
		Facing = normalize(float3(N.x * (1.0f - Flat), N.y * (1.0f - Flat), N.z));
		float Coarse = sqrt(sqrt(Lost));
		Finish = Two(saturate(lerp(Coarse, 0.85f, max(White, Hz))), 0.25f * (1.0f - White) * Clear);
		Said = Two(White, Hz);
	}
};
