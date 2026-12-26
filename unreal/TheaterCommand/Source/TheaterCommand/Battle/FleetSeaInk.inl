// THE FLEET SEA ON THE CHIP (Brian, 23 December 2026: "lets make the water more real"): the one text that the material
// M_FleetSea's Custom nodes hold (Tools/build_content.py, build_fleet_sea) and that the cloud's picture maker
// (Tools/fleet_sea/look.cpp) compiles as C++ through stand-ins for the shader's types, so that the sea seen in the cloud's
// pictures is the sea the Mac draws. The common part of C++ and HLSL only: float to float4 by name (.x, no .xyz), int,
// the plain functions, fixed loops, one struct. Textures are read through FS_READ and FS_READ_AT, which each side defines; FS_BRANCH before an if asks the graphics chip to skip what it leaves out.
//
// Places are metres round the point of the still sea under the eye, x east, y north, z up ("local"); the material turns
// them into the engine's own. The numbers a frame needs (Battle/FleetSea.cpp sets them, FleetSeaNumbers.h names them):
//   Fan0    left (radians), span, near, scale        Fan1    grow, rows, columns, the eye's height
//   Foot    the fan's own foot, from the eye's (east, north)
//   Turn0   the eye's place in band 0 and band 1's squares (0 to 1, two each)     Turn1  bands 2 and 3
//   Per0, Per1  the way each band's square lies, over its length: (cos, sin) of bands 0 and 1, then 2 and 3
//   Cells   each band's metres a point
//   Foam    where foam first shows and lies whole (the squeeze), streaks' strength, the lace's 1 / size
//   Slope   the slopes' square under an e-fold of wave length, the shortest wave, how many e-folds, the finest ripples' own
//   Wind    the way the waves run (east, north), the streaks' 1 / length, the slow patches' 1 / size
//   Sky     the sky's light low over the sea, and how fast it falls off with height (1 / radians)
//   High    the sky's light higher up, and the reflection's strength
//   Deep    the water's own colour, and the light through a crest's strength
//   Haze    how much of the sky the far sea takes, 1 / the distance it takes it over (by the eye's height), its sharpness;
//           and the water's squeeze in the mean, less one
//   Sun     toward the sun (east, north, up), its light through the water
//   Win0, Win1  a wake window: its middle from the eye (east, north), 1 / its size, 1 if it is on
//   Fire0 to Fire3  a fire over the water: its foot from the eye (east, north), how high its flames stand, how bright (0: none);
//           its smoke stands over it as broad as it is, and leans the way the waves run
//   Fires   half how broad each of the four is as the eye sees it, Deeps half how deep along the eye's way (metres)
//   Lain    the eye's place on the sea, from a point of it that stays the same: every pattern that rests on the water (the foam's
//           net, the gusts, the streaks, the tears in the oil) is laid out by it, or it would go along with the camera; and how far oil
//           has drifted down the wind
//   Kept    where the old foam that a crest leaves first shows and lies whole (the squeeze kept), that squeeze in the mean, less
//           one, and how thick the foam is at the most
//   Lift    1 / the height at which a crest is thin, then a point of window 0 and of window 1 (metres), and 1 / how much
//           water a point covers when half the squeeze's spread is too fine for it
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
	float2 Rest(float2 Uv, float4 Fan0, float4 Fan1, float4 Foot)
	{
		float Way = Fan0.x + Fan0.y * Uv.x;
		float Out = Fan0.z + Fan0.w * (exp(Fan1.x * RowOf(Uv.y)) - 1.0f);
		return Two(Foot.x + cos(Way) * Out, Foot.y + sin(Way) * Out);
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
		float Up = 0.0f;
		FS_BRANCH if (In0 > 0.0f) { Up = FS_READ_AT(Shape0, Uv0, LevelOf(Apart1, Lift.y)).z * In0; }
		FS_BRANCH if (In1 > 0.0f) { Up = Up + FS_READ_AT(Shape1, Uv1, LevelOf(Apart1, Lift.z)).z * In1; }
		return Up;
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

	// (the share of a bell of slopes that lies under X, X in the bell's own widths, from -1 to 1: the error function, within
	// a hundredth)
	float Under(float X)
	{
		float R = sqrt(1.0f - exp(-1.2732f * X * X));
		return X < 0.0f ? -R : R;
	}

	// (a fire over the water and its smoke, seen in the rough mirror of the waves, and its light on the foam. At is the point,
	// from the eye; Lx, Ly the slope of the water there as the eye sees it; Vary the slopes' square too fine to draw. The
	// flames stand in ragged tongues all over their slick, half Rw across the eye's way and half Rd along it, the smoke as a
	// dark column over them that leans down the wind: of the little faces of the water, the share that turns the one or the
	// other to the eye mirrors it, and only the rest the sky. Out: the flames' light, and the share of the sky the smoke hides)
	float4 Fired(float2 At, float Up, float Lx, float Ly, float Vary, float3 ToEye, float Mirror, float White, float4 Fire, float Rw, float Rd, float4 Wind)
	{
		float Dx = Fire.x - At.x, Dy = Fire.y - At.y, Mid = max(sqrt(Dx * Dx + Dy * Dy), 0.01f);
		// (where the point lies against the slick: 1 on its edge, under it inside. From inside, the flames mirrored to the eye
		// are those behind the point; from outside, the nearest of them give the mirror its foot)
		float Way = max(sqrt(Fire.x * Fire.x + Fire.y * Fire.y), 0.01f), Ux = Fire.x / Way, Uy = Fire.y / Way;
		float Ahead = Dx * Ux + Dy * Uy, Aback = Dy * Ux - Dx * Uy, Far = Mid / max(Fire.z, 1.0f);
		// (nothing of it shows on most of the sea: behind the fire, far to its side, or more than a hundred flames' heights off)
		FS_BRANCH if (Fire.w <= 0.0f || Far > 110.0f || abs(Aback) > Rw + 4.0f * Fire.z + max(Ahead, 0.0f) || Ahead < -Rd - 3.0f * Fire.z) { return float4(0.0f, 0.0f, 0.0f, 0.0f); }
		float Pd = Ahead / Rd, Pw = Aback / Rw, Reach = max(sqrt(Pd * Pd + Pw * Pw), 0.01f), Shown = (1.0f - Ease(60.0f, 110.0f, Far)) * Ease(-Rd - 3.0f * Fire.z, 0.0f, Ahead);
		float In = 1.0f - Ease(0.7f, 1.4f, Reach);
		float Wx = Dx / Mid + (Ux - Dx / Mid) * In, Wy = Dy / Mid + (Uy - Dy / Mid) * In, Wl = 1.0f / max(sqrt(Wx * Wx + Wy * Wy), 0.05f);
		Wx = Wx * Wl;
		Wy = Wy * Wl;
		float Off = Mid * max(1.0f - 1.0f / Reach, 0.0f) + 0.40f * Fire.z + 0.35f * Rd, Mean = Off + 0.4f * Rd, Shift = Dy * Wx - Dx * Wy;
		float Vz = max(ToEye.z, 0.02f), Toward = ToEye.x * Wx + ToEye.y * Wy, Aside = ToEye.y * Wx - ToEye.x * Wy;
		float Width = sqrt(max(Vary, 1e-5f)), Along = Lx * Wx + Ly * Wy, Across = Ly * Wx - Lx * Wy;
		// Where the water as it lies here points the eye: how high, and how far to the side.
		float Nz = 1.0f / sqrt(1.0f + Lx * Lx + Ly * Ly), Twice = 2.0f * (Vz - Along * Toward - Across * Aside) * Nz * Nz;
		float Ma = max(-Along * Twice - Toward, 0.05f), Mc = -Across * Twice - Aside, Mz = max(Twice - Vz, 0.0f);
		float High = Up + Off * Mz / Ma, Hit = Mean * Mc / Ma - Shift;
		// The flames: taller toward the middle, in tongues that never stand still (the fire's own flicker moves them).
		float X = Hit / Rw, Edge = min(X * X, 1.0f), Beat = Hit / Fire.z;
		float Tongues = 0.74f + 0.24f * sin(Beat * 3.1f + 11.0f * Fire.w + 0.7f * Rw) + 0.18f * sin(Beat * 6.7f - 17.0f * Fire.w);
		float Tall = Fire.z * Tongues * (1.0f - 0.7f * Edge * Edge);
		// (what the slope must be to turn a height over the fire to the eye, along the line to it; and a place beside its middle)
		float Z0 = max(-Up, -0.5f * Off) / Off, Z1 = max(Tall - Up, 0.02f) / Off, C0 = 1.0f / sqrt(1.0f + Z0 * Z0), C1 = 1.0f / sqrt(1.0f + Z1 * Z1);
		float A0 = -(C0 + Toward) / max(Z0 * C0 + Vz, 0.01f), A1 = -(C1 + Toward) / (Z1 * C1 + Vz);
		float Hz = 0.5f * (Z0 * C0 + Z1 * C1) + Vz, E0 = (Shift - Rw) / Mean, E1 = (Shift + Rw) / Mean;
		float S0 = -(E0 / sqrt(1.0f + E0 * E0) + Aside) / Hz, S1 = -(E1 / sqrt(1.0f + E1 * E1) + Aside) / Hz;
		float Turned = 0.25f * max(Under((A1 - Along) / Width) - Under((A0 - Along) / Width), 0.0f) * abs(Under((S0 - Across) / Width) - Under((S1 - Across) / Width));
		// (the smoke, from the flames' own middle up: one column, as broad as the fire at its foot, drawn in over it and further
		// down the wind the higher)
		float Climb = clamp(High, 0.0f, 6.0f * Fire.z), Lean = Shift + 0.60f * Climb * (Wind.y * Wx - Wind.x * Wy), Wide = Rw * (1.0f - 0.3f * min(Climb / (3.0f * Fire.z), 1.0f)) + 0.06f * Climb;
		float Sz = max(0.6f * Fire.z - Up, 0.0f) / Off, Cz = 1.0f / sqrt(1.0f + Sz * Sz), B0 = -(Cz + Toward) / (Sz * Cz + Vz);
		float Kz = max(Mz, Sz * Cz) + Vz, G0 = (Lean - Wide) / Mean, G1 = (Lean + Wide) / Mean;
		float T0 = -(G0 / sqrt(1.0f + G0 * G0) + Aside) / Kz, T1 = -(G1 / sqrt(1.0f + G1 * G1) + Aside) / Kz;
		float Hid = 0.25f * (1.0f - Under((B0 - Along) / Width)) * abs(Under((T0 - Across) / Width) - Under((T1 - Across) / Width));
		Hid = 0.92f * Hid * saturate(2.5f * Fire.w) * Shown;
		// (the flames as the effects kit draws them: brightest and yellow at the foot, dim and red at their tips, with dark
		// gaps between. On rough water each bit of it mirrors many of them at once, and only their mean is left)
		float Blur = 2.0f * Width * Mean / Fire.z, Fine = exp(-1.4f * Blur), Tip = clamp(High / max(Tall, 0.5f), 0.0f, 1.0f);
		Tip = 0.45f + (Tip - 0.45f) * Fine;
		float Gaps = 0.5f + 0.5f * sin(Beat * 3.7f + 6.0f * Fire.w + Rw) * sin(Beat * 8.3f + 2.5f * Tip - 9.0f * Fire.w);
		float Fills = min(1.1f * Fire.z * Rw / (Mean * Mean + 0.2f * Fire.z * Fire.z), 1.6f);
		float Much = (1.0f - White) * Mirror * Turned * (0.75f + Fine * (2.2f * Gaps * Gaps - 0.65f)) * Fire.w * Shown, Cloth = (0.10f * White + 0.006f) * Fills * Fire.w;
		return float4((2.75f - 1.25f * Tip) * Much + 1.9f * Cloth, (1.40f - 1.10f * Tip) * Much + 0.92f * Cloth, (0.11f - 0.10f * Tip) * Much + 0.08f * Cloth, Hid);
	}

	// ---- Ships' oil.

	// What a point of it holds (Battle/SeaOil says where oil lies and how thick; the flat sea's own way to paint it is
	// Battle/SeaOilInk.inl, and this follows it). Fuel oil is a skin, not a stain: torn down the wind into broad patches, streaks,
	// rags and threads, all but black where it is thick and brown where it thins or the sea has beaten water into it; round it lies a
	// silver sheen a thousandth as thick, with a breath of colour at its own rim, close by. Lies: the place on the water; Backs: how
	// the small waves lean there down the wind, for it gathers on their backs. Out: how much of the water thick oil hides, how much
	// of the rest its sheen, how deep the oil is there (0 to 1) and how far within its rim the sheen; Curds the brown in it.
	float4 Torn(float2 Lies, float2 Gx, float2 Gy, float Most, float Thick, float Thin, float Backs, float Drift, float4 Wind, FS_TEXTURE(Lace), FS_OUT(float) Curds)
	{
		// (the place along the wind and across it, drifting with the oil. Four sizes, none of which goes into another; the broad
		// patches pull the next about, and the finest are read near the eye only)
		float Down = Lies.x * Wind.x + Lies.y * Wind.y - Drift, Over = Lies.y * Wind.x - Lies.x * Wind.y;
		float2 Dx = Two(Gx.x * Wind.x + Gx.y * Wind.y, Gx.y * Wind.x - Gx.x * Wind.y), Dy = Two(Gy.x * Wind.x + Gy.y * Wind.y, Gy.y * Wind.x - Gy.x * Wind.y);
		float4 Wide = FS_READ(Lace, Two(Down * 0.0023f + 0.13f, Over * 0.0047f), Two(Dx.x * 0.0023f, Dx.y * 0.0047f), Two(Dy.x * 0.0023f, Dy.y * 0.0047f));
		float2 Pulled = Two(Down + 60.0f * Wide.w, Over + 26.0f * Wide.w + 9.0f * Wide.x);
		float4 Drawn = FS_READ(Lace, Two(Pulled.x * 0.0071f, Pulled.y * 0.0193f), Two(Dx.x * 0.0071f, Dx.y * 0.0193f), Two(Dy.x * 0.0071f, Dy.y * 0.0193f));
		float4 Rags = FS_READ(Lace, Two(Pulled.x * 0.0317f + 0.31f, Pulled.y * 0.0710f), Two(Dx.x * 0.0317f, Dx.y * 0.0710f), Two(Dy.x * 0.0317f, Dy.y * 0.0710f));
		float Close = saturate(1.5f - Most * 5.0f), Threads = 0.5f;
		FS_BRANCH if (Close > 0.0f) { Threads = lerp(0.5f, FS_READ(Lace, Two(Down * 0.137f + 0.21f * Rags.w, Over * 0.251f), Two(Dx.x * 0.137f, Dx.y * 0.251f), Two(Dy.x * 0.137f, Dy.y * 0.251f)).x, Close); }
		float Net = 0.20f * Wide.w + 0.20f * Drawn.w + 0.18f * Drawn.x + 0.25f * Rags.x + 0.17f * Threads;
		Net = saturate((Net - 0.5f) * 2.2f + 0.5f + 1.2f * Backs);
		// (its edge is as crisp as the picture can show it)
		float Edge = 0.022f + 0.10f * saturate(Most * 0.35f), Lay = Thick * 1.16f - 0.06f - 0.90f * Net, Shimmers = Thin * 1.10f - 0.10f - 0.50f * Net;
		float Black = Ease(-Edge, Edge, Lay), Deep = saturate(Lay * 5.0f);
		Curds = Ease(0.50f, 0.86f, 0.30f * Drawn.x + 0.40f * Rags.x + 0.30f * Threads + 0.9f * Backs) * 0.45f;
		float Oil = Black * lerp(0.80f, 0.985f, Deep);
		return float4(Oil, Ease(-2.0f * Edge, 2.0f * Edge, Shimmers) * lerp(0.35f, 1.0f, saturate(Shimmers * 2.2f)) * (1.0f - Oil), Deep, Shimmers);
	}

	// ---- A point of the picture.

	// What the water is there. At: its place on the still sea, before the waves pushed it, with how it runs across the
	// picture (Gx a point to the right, Gy a point down). Stands: where it stands now, which the ships' marks go by, and Up how
	// high (the waves and the wakes, as the sheet's points have it). ToEye: the way to the eye, Off: how far it is (metres).
	// Out: Base the paint the lamps light, Glow the light it gives itself (the sky mirrored, the light through a crest, the
	// haze), Facing its face, Finish its roughness, its specular share and how much of the sky's soft light the lamps may lay on
	// it (clear water takes its sky from Glow, foam from the lamps as every ship does), Said the foam and the haze (for the tests).
	// (a ship seen in the water beside her: the share of what the water mirrors here that is she, not sky. At is the point, from
	// the eye; Wx, Wy the way the mirror looks along the sea (one long), Rise how high it looks and Blur how far to either side of
	// that the ripples too fine to draw spread it. She stands on the oval of her length and her beam, lower toward her ends)
	float Shipped(float2 At, float Wx, float Wy, float Rise, float Blur, float4 Ship, float Beam, float Top)
	{
		float Px = At.x - Ship.x, Py = At.y - Ship.y, Half2 = Ship.z * Ship.z + Ship.w * Ship.w, Way2 = Px * Px + Py * Py;
		FS_BRANCH if (Top <= 0.05f || Way2 > 1.5f * Half2 + 700.0f * Top * Top) { return 0.0f; }
		// (in her own measure, in which she is a circle one wide)
		float Half = sqrt(max(Half2, 1.0f)), Wide = Half * Beam;
		float Pa = (Px * Ship.z + Py * Ship.w) / Half2, Pb = (Py * Ship.z - Px * Ship.w) / Wide, Qa = (Wx * Ship.z + Wy * Ship.w) / Half2, Qb = (Wy * Ship.z - Wx * Ship.w) / Wide;
		float Qq = max(Qa * Qa + Qb * Qb, 1e-8f), Along = -(Pa * Qa + Pb * Qb) / Qq;
		float Past = Pa * Pa + Pb * Pb - Along * Along * Qq, Off = max(Along - sqrt(max(1.0f - Past, 0.0f) / Qq), 0.0f);
		// (from how far beside her line the ripples still bring her: a rough mirror draws all things long, and hardly any wider)
		float Soft = 0.10f + 1.4f * Blur * (0.10f + Rise) * max(Along, 0.0f) / (Wide * sqrt(Qq));
		float In = 1.0f - Ease(1.0f - 0.5f * Soft, 1.0f + 1.5f * Soft, sqrt(max(Past, 0.0f)));
		float Place = min(abs(Pa + Qa * Off), 1.0f), Middle = 1.0f - Place * Place;
		float Up = Top * (0.36f + 0.64f * Middle * Middle) / (Off + 1.0f);
		// (the angle under which her top is seen from here, to a hundredth)
		Up = Up / (1.0f + 0.28f * min(Up * Up, 3.0f));
		return In * Ease(-1.0f, 1.0f, (Up - Rise) / (0.7f * Blur + 0.02f)) * saturate(Along * 0.5f + 1.0f) * saturate(4.0f - 4.0f * Way2 / (1.5f * Half2 + 700.0f * Top * Top));
	}

	void Water(float2 At, float2 Stands, float Up, float2 Gx, float2 Gy, float3 ToEye, float Off,
		float4 Turn0, float4 Turn1, float4 Per0, float4 Per1, float4 Foam, float4 Slope, float4 Wind, float4 Sky, float4 High, float4 Deep, float4 Haze, float4 Sun,
		float4 Win0, float4 Win1, float4 Lift, float4 Kept, float4 Lain, float4 Fire0, float4 Fire1, float4 Fire2, float4 Fire3, float4 Fires, float4 Deeps, float4 Ship0, float4 Ship1, float4 Ship2, float4 Ship3, float4 Beams, float4 Tops, FS_TEXTURES4(L), FS_TEXTURE(Lace), FS_TEXTURE(Mark0), FS_TEXTURE(Mark1), FS_TEXTURE(Shape0), FS_TEXTURE(Shape1),
		FS_OUT(float3) Base, FS_OUT(float3) Glow, FS_OUT(float3) Facing, FS_OUT(float3) Finish, FS_OUT(float2) Said)
	{
		// How much water the point covers: the longer way (along the line of sight, far off) and the shorter.
		float LongX = sqrt(Gx.x * Gx.x + Gx.y * Gx.y), LongY = sqrt(Gy.x * Gy.x + Gy.y * Gy.y);
		float Most = max(max(LongX, LongY), 1e-4f), Least = max(min(LongX, LongY), 1e-4f);
		// (the shortest wave that can be drawn here)
		float Finer = 2.6f * sqrt(Most * max(Least, Most * 0.06f));
		// (a picture read at a slant is read up to eight times along the point's longer way, the dearest thing on the sea. What has
		// no fine lines in it, the gusts and the wakes seen from far, is read over a rounder point: three times at most)
		float RoundX = max(1.0f, LongY / max(3.0f * LongX, 1e-4f)), RoundY = max(1.0f, LongX / max(3.0f * LongY, 1e-4f));
		float2 Rx = Gx * RoundX, Ry = Gy * RoundY;
		// The wakes.
		float2 Uv0 = WinUv(Stands, Win0), Uv1 = WinUv(Stands, Win1);
		float In0 = WinIn(Uv0, Win0), In1 = WinIn(Uv1, Win1) * (1.0f - In0);
		float4 Mark = float4(0.0f, 0.0f, 0.0f, 0.0f), Shape = float4(0.0f, 0.0f, 0.0f, 0.0f);
		FS_BRANCH if (In0 > 0.0f)
		{
			Mark = FS_READ(Mark0, Uv0, Gx * Win0.z, Gy * Win0.z) * In0;
			Shape = FS_READ(Shape0, Uv0, Rx * Win0.z, Ry * Win0.z) * In0;
		}
		FS_BRANCH if (In1 > 0.0f)
		{
			Mark = Mark + FS_READ(Mark1, Uv1, Rx * Win1.z, Ry * Win1.z) * In1;
			Shape = Shape + FS_READ(Shape1, Uv1, Rx * Win1.z, Ry * Win1.z) * In1;
		}
		// The waves: their slopes, how squeezed the water is, how squeezed it was.
		float4 A = FS_READ(L0, Two(Turn0.x, Turn0.y) + Laid(At, Per0.x, Per0.y), Laid(Gx, Per0.x, Per0.y), Laid(Gy, Per0.x, Per0.y));
		float4 B = FS_READ(L1, Two(Turn0.z, Turn0.w) + Laid(At, Per0.z, Per0.w), Laid(Gx, Per0.z, Per0.w), Laid(Gy, Per0.z, Per0.w));
		// (the two finer sizes end where their longest wave is too fine to draw: 7.5 and 76 times the shortest of all (Field::Begin).
		// Past that they are left unread, and the roughness below has them)
		float KeepC = 1.0f - Ease(110.0f, 170.0f, Finer / Slope.y), KeepD = 1.0f - Ease(5.0f, 9.0f, Finer / Slope.y);
		float4 C = float4(0.0f, 0.0f, 1.0f, 1.0f), D = float4(0.0f, 0.0f, 1.0f, 1.0f);
		FS_BRANCH if (KeepC > 0.0f) { C = FS_READ(L2, Two(Turn1.x, Turn1.y) + Laid(At, Per1.x, Per1.y), Laid(Gx, Per1.x, Per1.y), Laid(Gy, Per1.x, Per1.y)); }
		FS_BRANCH if (KeepD > 0.0f) { D = FS_READ(L3, Two(Turn1.z, Turn1.w) + Laid(At, Per1.z, Per1.w), Laid(Gx, Per1.z, Per1.w), Laid(Gy, Per1.z, Per1.w)); }
		float Smooth = saturate(Mark.z);
		float ChopLeft = (1.0f - 0.55f * Smooth) * KeepC, RippleLeft = 1.0f - 0.9f * Smooth;
		// (the place on the water itself, by which its patterns are laid)
		float2 Lies = Two(At.x + Lain.x, At.y + Lain.y);
		// The oil, thick and thin, and what it leaves of the waves: under thick oil they run on nearly whole, under a sheen the small
		// ones are a third less.
		float4 Oily = float4(0.0f, 0.0f, 0.0f, 0.0f);
		float Curds = 0.0f;
		FS_BRANCH if (Mark.w + Shape.w > 0.004f)
		{
			Oily = Torn(Lies, Gx, Gy, Most, saturate(Mark.w), saturate(Shape.w), (C.x + 1.3f * D.x) * Wind.x + (C.y + 1.3f * D.y) * Wind.y, Lain.z, Wind, FS_GIVEN(Lace), Curds);
			ChopLeft = ChopLeft * (1.0f - 0.10f * Oily.x);
			RippleLeft = RippleLeft * (1.0f - (0.36f + 0.12f * (1.0f - Oily.z)) * Oily.x - 0.48f * Oily.y);
		}
		float FineLeft = RippleLeft * KeepD;
		float Sx = A.x + B.x + C.x * ChopLeft + D.x * FineLeft + Shape.x;
		float Sy = A.y + B.y + C.y * ChopLeft + D.y * FineLeft + Shape.y;
		float Squeeze = 1.0f + (A.z - 1.0f) + (B.z - 1.0f) + (C.z - 1.0f) * (0.6f * ChopLeft) + (D.z - 1.0f) * (0.15f * FineLeft);
		float Was = (A.w - 1.0f) + (B.w - 1.0f) + (C.w - 1.0f) * (0.6f * ChopLeft);

		// The wind's slow patches: the ripples lie thicker in one than in the next.
		float4 Patch = FS_READ(Lace, Lies * Wind.w, Rx * Wind.w, Ry * Wind.w);
		float4 Patch2 = FS_READ(Lace, float2(Lies.y * 0.37f + Lies.x * 0.11f, Lies.y * 0.11f - Lies.x * 0.37f) * Wind.w, float2(Rx.y, -Rx.x) * (0.386f * Wind.w), float2(Ry.y, -Ry.x) * (0.386f * Wind.w));
		float Gust = (Patch.w + Patch2.w) - 1.0f; // -1 to 1, about 0
		float Rippled = saturate(1.0f + 0.55f * Gust) * RippleLeft;

		// What is too fine to draw here roughens the water instead: the slopes' square is shared evenly over the wave lengths.
		float Lost = Slope.x * clamp(log(max(Finer, Slope.y) / Slope.y), 0.0f, Slope.z) + Slope.w;
		Lost = Lost * (0.55f + 0.45f * Rippled) * (1.0f - 0.45f * Oily.x - 0.40f * Oily.y);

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
		// (oil gives back twice as much of the light that falls on it straight, its sheen a little more than water)
		Mirror = Mirror * (1.0f + 0.32f * Oily.x + 0.12f * Oily.y) + (1.0f - Mirror) * (0.026f * Oily.x + 0.010f * Oily.y);
		float Back = 2.0f * Seen * N.z - ToEye.z; // (how far up the mirrored way points)
		float Rise = asin(clamp(Back, -1.0f, 1.0f));
		Rise = abs(Rise) + 1.15f * Rough * (1.0f - 0.7f * Low);
		float3 Reflected = SkyAt(Rise, Sky, High) * (Mirror * High.w);
		// (the ships beside it: where she stands in the mirror there is no sky, but the gray of her side, in the sky's soft light and,
		// if that is the side the sun is on, the sun's)
		FS_BRANCH if (Tops.x > 0.05f)
		{
			float Mx = 2.0f * Seen * N.x - ToEye.x, My = 2.0f * Seen * N.y - ToEye.y, Ml = 1.0f / max(sqrt(Mx * Mx + My * My), 0.02f);
			Mx = Mx * Ml;
			My = My * Ml;
			float Hidden = (1.0f - Shipped(Stands, Mx, My, Rise, 1.3f * Rough, Ship0, Beams.x, Tops.x)) * (1.0f - Shipped(Stands, Mx, My, Rise, 1.3f * Rough, Ship1, Beams.y, Tops.y))
				* (1.0f - Shipped(Stands, Mx, My, Rise, 1.3f * Rough, Ship2, Beams.z, Tops.z)) * (1.0f - Shipped(Stands, Mx, My, Rise, 1.3f * Rough, Ship3, Beams.w, Tops.w));
			// (dark at her foot, lighter higher up: so each wave's face still shows by itself in her shape)
			float Side = (0.10f + 0.36f * Sun.w * saturate(-(Mx * Sun.x + My * Sun.y))) * (0.35f + 1.9f * saturate(Rise));
			Reflected = Reflected * Hidden + float3(Sky.x, Sky.y, Sky.z) * (Side * Mirror * (1.0f - Hidden));
		}

		// The foam: where the crests are pressed together, and what they leave behind them; the ships' own over it.
		float Far = saturate(Most * 0.62f - 0.30f);
		// (the lace comes again every 17 m, which a long wake seen from above would show as rungs: the slow patches pull it about,
		// and the same lace drawn eleven times as large takes over as the small one gets too fine to see)
		float2 Along = Two(Wind.x * Wind.z, Wind.y * Wind.z);
		float4 Large = FS_READ(Lace, Laid(Lies, Along.x, Along.y), Laid(Rx, Along.x, Along.y), Laid(Ry, Along.x, Along.y));
		// (seen from high up the smaller waves are too fine to draw, and what is left of the squeeze would hardly reach where foam
		// begins, a sea without a crest on it: it is spread round its mean as wide again as the whole sea's, so that as much of
		// the water breaks as near by, each crest a point or two large. Far enough off too little is left to go by, and it ends)
		float Wider = min(1.0f + pow(Finer * Lift.w, 0.85f), 2.2f);
		// (more of them break where a gust runs, which also keeps the waves' own squares, side by side to the horizon, from
		// showing as rows; so does letting them go toward the far sea)
		float Gate = Foam.x - 1.0f - Haze.w + 0.30f * Haze.w * (1.0f - 4.0f * Gust) * saturate(Wider - 1.0f);
		// (and no two seas break alike: here a whole crest goes over, there only its tip, so that they are not all of a size)
		Gate = Gate + 0.30f * (Large.w - 0.5f) - 0.065f;
		float Break = (Gate - (Squeeze - 1.0f - Haze.w) * Wider) / max(Foam.x - Foam.y, 1e-3f), Calm = (1.0f - 0.8f * Smooth) * (1.0f - 0.8f * Ease(12.0f, 60.0f, Finer));
		float Crest = saturate(Break) * Calm;
		Crest = lerp(Crest, 0.76f * sqrt(Crest), Far); // (and none fills its point: many dull ones, not a few as white as stars)
		// (what a crest leaves where it broke: thin foam, that lies there some seconds more and goes)
		float Left = saturate((Kept.x - 1.0f - Kept.z - (Was - Kept.z) * Wider) / max(Kept.x - Kept.y, 1e-3f)) * (1.0f - 0.8f * Smooth) * (1.0f - 0.8f * Ease(12.0f, 60.0f, Finer));
		// (the wind's long streaks, thin and dull, where it blows)
		float Streaks = Ease(0.80f, 1.0f, Large.z) * Foam.z * saturate(0.6f + Gust) * (1.0f - Smooth);
		float Much = 1.0f - (1.0f - Crest) * (1.0f - Streaks * 0.5f) * (1.0f - saturate(Mark.y));
		float Thick = saturate(Mark.x), White = 0.0f, Bright = 0.0f;
		// (most of the sea has no foam on it: the lace is read only where there is some)
		FS_BRANCH if (max(Much + Left + Thick, Break + 0.9f) > 0.03f)
		{
			float2 LaceAt = float2(Lies.x * Foam.w + 1.7f * Patch.w, Lies.y * Foam.w - 1.7f * Patch2.w);
			float4 Lc = float4(0.0f, 0.0f, 0.0f, 0.0f), Ls = float4(0.0f, 0.0f, 0.0f, 0.0f);
			FS_BRANCH if (Far < 1.0f)
			{
				Lc = FS_READ(Lace, LaceAt, Gx * Foam.w, Gy * Foam.w);
				// (the finer one drawn out down the wind, which combs the foam)
				float2 Comb = Two(1.1f * Foam.w, 3.2f * Foam.w);
				Ls = FS_READ(Lace, Two((Lies.x * Wind.x + Lies.y * Wind.y) * Comb.x + 0.6f * Patch2.w, (Lies.y * Wind.x - Lies.x * Wind.y) * Comb.y + 0.6f * Patch.w),
					Two((Gx.x * Wind.x + Gx.y * Wind.y) * Comb.x, (Gx.y * Wind.x - Gx.x * Wind.y) * Comb.y), Two((Gy.x * Wind.x + Gy.y * Wind.y) * Comb.x, (Gy.y * Wind.x - Gy.x * Wind.y) * Comb.y));
			}
			float Net = lerp(Lc.x * 0.62f + Ls.x * 0.38f, Large.x, 0.15f + 0.55f * saturate(Most * 1.5f - 0.25f));
			// (a crest does not break along a clean line: the lace tears its edge and holes in it, as far as the lace can be drawn)
			float Tear = 0.5f * Lc.x + 0.5f * Ls.x;
			// (gone by where the lace is no longer read, or its last flecks and the green round them end along a ruled edge)
			Crest = lerp(saturate(0.80f * Break + 2.6f * (0.46f - Tear)) * Calm * saturate(2.5f * Break + 2.1f), Crest, Far);
			Much = 1.0f - (1.0f - Crest) * (1.0f - Streaks * 0.5f) * (1.0f - saturate(Mark.y));
			// (thin foam is a net with the water showing through it, thick foam a sheet)
			White = lerp(Ease(0.07f + 0.70f * Net, 0.36f + 0.70f * Net, Much) * (0.32f + 0.68f * Much), Much * Much * (0.9f - 0.1f * Much), Far);
			// (the old foam is a net of fine bubbles that the water shows through, in holes first)
			float Veil = saturate(0.5f + 2.2f * (0.62f * Left - Tear * 0.95f + 0.10f));
			Left = lerp(Left * Veil, Left, 0.35f + 0.65f * Far);
			White = 1.0f - (1.0f - White) * (1.0f - Kept.w * lerp(Veil * saturate(2.0f * Left), 0.20f * Left, Far));
			// (fresh from a bow or a screw it is thick: in heaps and hollows, and holes in it from the first)
			White = max(White, lerp(Ease(0.0f, 0.42f, Thick * 1.34f - 0.76f * Net - 0.14f * Ls.y - 0.16f * Lc.w + 0.04f) * saturate(Thick * 12.0f), Thick * (0.55f + 0.42f * Thick), Far));
			Bright = lerp(0.20f + 0.36f * Ls.y + 0.62f * Lc.y * (1.0f - 0.45f * Lc.x) + 0.34f * (1.0f - Tear) + 0.12f * Lc.w, 0.86f, Far) * lerp(0.66f + 0.30f * Patch2.y + 0.36f * Large.w, 0.98f, Far) * lerp(0.70f, 1.0f, saturate(Much * 1.1f + Thick));
			// (from a ship's rail those heaps are as smooth as cotton wool, and what a crest leaves behind it a gray smear: there
			// all of it is worked out of finer lace, bubbles and rafts of them, with the water of the wave in its hollows)
			float Nigh = Ease(0.30f, 0.07f, Most) * saturate(max(Thick * 6.0f, 9.0f * White));
			FS_BRANCH if (Nigh > 0.0f)
			{
				float2 RaftAt = Two(LaceAt.x * 1.9f + 0.4f * Large.w, LaceAt.y * 1.9f - 0.4f * Large.w), BeadAt = Two(LaceAt.y * 7.1f + 0.31f, 0.17f - LaceAt.x * 7.1f);
				float4 Raft = FS_READ(Lace, RaftAt, Gx * (1.9f * Foam.w), Gy * (1.9f * Foam.w));
				float4 Bead = FS_READ(Lace, BeadAt, Two(Gx.y, -Gx.x) * (7.1f * Foam.w), Two(Gy.y, -Gy.x) * (7.1f * Foam.w));
				float Holes = 0.68f * Raft.x + 0.32f * Bead.x, Body = (1.0f - exp(-1.9f * Thick)) * (0.44f + 0.86f * Lc.w);
				float Heaped = Ease(0.02f, 0.40f, 1.42f * Body - 0.94f * Holes);
				// (a crest's: whole at its heart, torn to threads at its rim; the old foam's: the net's cords alone)
				float Fresh = Ease(0.0f, 0.34f, 1.24f * Much - 0.98f * Holes), Cords = Ease(0.0f, 0.46f, 0.92f * Left - 1.06f * Holes + 0.08f);
				float Strewn = 1.0f - (1.0f - Fresh) * (1.0f - 0.72f * Cords);
				White = lerp(White, max(Heaped, Strewn * (1.0f - Thick)), Nigh);
				// (heaps are lit by their hollows; a net's cords are white, whichever way they run)
				float Heaps = (0.10f + 0.34f * Bead.y + 0.56f * Raft.y * (0.4f + 0.6f * Bead.x) + 0.34f * Heaped) * (0.62f + 0.40f * Raft.w + 0.24f * Patch2.y);
				float Nets = (1.02f - 0.62f * Holes + 0.12f * Bead.y) * (0.60f + 0.28f * Raft.w + 0.20f * Lc.w);
				Bright = lerp(Bright, lerp(Nets, Heaps, saturate(2.2f * Thick)), Nigh);
			}
		}

		// (in thick oil little is left of any foam: what a crest breaks there goes at once, and the ships' own shows in its holes)
		White = White * (1.0f - (0.99f - 0.04f * Thick) * Oily.x) * (1.0f - 0.25f * Oily.y);

		// The water's own light: dark, greener where the air the foam drove down still hangs in it, and where a crest stands
		// thin between the eye and the light.
		float Bubbles = saturate(max(max(Much * 0.8f, Left * 0.5f), saturate(Mark.x * 1.2f + Mark.y * 0.7f)));
		float3 Own = float3(Deep.x + 0.016f * Bubbles, Deep.y + 0.050f * Bubbles, Deep.z + 0.048f * Bubbles);
		float Against = saturate(-(ToEye.x * Sun.x + ToEye.y * Sun.y) * 0.75f + 0.25f);
		float Thin = saturate(Up * Lift.x + 0.15f) * saturate(1.0f - N.z + 0.25f) * (0.25f + 0.75f * Against * Against) * Deep.w * (1.0f - White);
		float3 Through = float3(0.010f, 0.060f, 0.052f) * (Thin * Sun.w);
		// (looked down on, the light that comes back up out of the deep shows through the mirror: bluer and stronger than along
		// the water, and not the same everywhere, for clouds and gusts pass over it)
		float Down = Ease(0.12f, 0.70f, Low);
		Own = float3(Own.x * (1.0f + 0.45f * Down), Own.y * (1.0f + 1.05f * Down), Own.z * (1.0f + 1.50f * Down)) * (1.0f + 0.45f * Down * Gust);
		// (thick oil is black, and brown where it thins and where the sea has beaten water into it; its sheen a grey silver veil)
		float3 Tar = lerp(float3(0.0250f, 0.0195f, 0.0120f), float3(0.0065f, 0.0074f, 0.0080f), Oily.z * (1.0f - Curds));
		Own = lerp(Own, Tar, Oily.x) + float3(0.0165f, 0.0190f, 0.0200f) * Oily.y;
		Through = Through * (1.0f - Oily.x);

		float Hz = Hazed(Off, Haze);
		float Clear = 1.0f - Hz;
		float3 Froth = float3(0.49f, 0.53f, 0.55f) * Bright;
		Base = (Own + (Froth - Own) * White) * Clear;
		// (the sky's soft light in the dark water itself, which the lamps leave out)
		float3 Soft = float3(Own.x * (High.x + Sky.x) * 0.36f, Own.y * (High.y + Sky.y) * 0.36f, Own.z * (High.z + Sky.z) * 0.36f);
		float3 Lit = Reflected + Through + Soft;
		// (at the rim of the sheen, near the eye, the colours of a film so thin, one after another: a breath of them)
		float Rim = Oily.y * Ease(0.0f, 0.06f, Oily.w) * (1.0f - Ease(0.16f, 0.42f, Oily.w)) * saturate(1.4f - Most * 0.9f);
		FS_BRANCH if (Rim > 0.0f)
		{
			float Film = Oily.w * 20.0f + 2.0f * Curds;
			Lit = Lit + float3(0.5f + 0.5f * cos(Film), 0.5f + 0.5f * cos(Film - 2.1f), 0.5f + 0.5f * cos(Film - 4.2f)) * (0.034f * Rim * Sky.y);
		}
		float3 Flames = float3(0.0f, 0.0f, 0.0f);
		FS_BRANCH if (Fire0.w + Fire1.w + Fire2.w + Fire3.w > 0.0f)
		{
			// (the faces the eye sees when it looks low lean its way)
			float Leans = 0.575f * Rough * (1.0f - 0.7f * Low), Flat2 = max(sqrt(ToEye.x * ToEye.x + ToEye.y * ToEye.y), 0.01f);
			float Ex = -N.x / max(N.z, 0.05f) - Leans * ToEye.x / Flat2, Ey = -N.y / max(N.z, 0.05f) - Leans * ToEye.y / Flat2;
			float4 Lights = Fired(Stands, Up, Ex, Ey, Lost, ToEye, Mirror, White, Fire0, Fires.x, Deeps.x, Wind) + Fired(Stands, Up, Ex, Ey, Lost, ToEye, Mirror, White, Fire1, Fires.y, Deeps.y, Wind)
				+ Fired(Stands, Up, Ex, Ey, Lost, ToEye, Mirror, White, Fire2, Fires.z, Deeps.z, Wind) + Fired(Stands, Up, Ex, Ey, Lost, ToEye, Mirror, White, Fire3, Fires.w, Deeps.w, Wind);
			Flames = float3(Lights.x, Lights.y, Lights.z);
			// (where the smoke stands in the mirror there is no sky, only its own dark brown)
			float Hides = min(Lights.w, 0.95f);
			Lit = Lit - Reflected * Hides + float3(0.030f, 0.025f, 0.021f) * (Mirror * Hides);
		}
		Lit = Lit * (1.0f - White) + Flames;
		Glow = Lit * Clear + float3(Sky.x, Sky.y, Sky.z) * Hz;
		// (foam lies on the wave: flatter than the ripples under it, lit as a rough cloth is)
		float Flat = 0.45f * White;
		Facing = normalize(float3(N.x * (1.0f - Flat), N.y * (1.0f - Flat), N.z));
		float Coarse = sqrt(sqrt(Lost));
		// (the sun's own path on it held to a good third of a clear day's: whole, it burns out half the picture toward the sun.
		// The engine takes the share of the grazing shine from the specular below 0.25, so this holds both)
		Finish = float3(saturate(lerp(Coarse, 0.85f, max(White, Hz))), (0.09f + 0.07f * Oily.x) * (1.0f - White) * Clear, White);
		Said = Two(White, Hz);
	}
};
