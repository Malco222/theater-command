// THE INK OF OIL ON THE STAGE'S SEA (the row "seaoil", 25 December 2026): one text for two compilers, as Battle/SeaFoamInk.inl
// is. In the game it is the text of M_SeaOil's Custom node (Tools/build_content.py, build_sea_oil); in the cloud the C++ compiler
// takes the same lines (Tools/fleet_sea), so what is tested and drawn there is what the graphics chip runs. Hence only what both
// read alike: float, float2 to float4, the plain functions, no loops, one struct; FS_TEXTURE, FS_GIVEN, FS_READ and FS_OUT are
// each side's own.
//
// Fuel oil on the sea is a skin, not a stain: the sea's own waves go on under it, the long ones whole and the smallest dulled, and
// each of them shines, for oil is smooth and gives back twice as much of the sky as water does. Where it lies thick it is all but
// black, brown where it thins; its edge is torn, crisp, and breaks up into patches and threads down the wind; round it lies a
// sheen a thousandth as thick, and at the sheen's own rim, close by, a breath of colour. (The first of this ink had a smooth face
// of a few long waves, and lay on the detailed water like a blurred stroke of paint; the owner, 25 December: "the oil doesnt look
// nearly as good as the water detail".)
//
// The waves are the water's own: the same picture ("Ripples", CampaignTextures::MakeWaterBumps) read by the same six vectors as
// M_StageSea reads it (AAirStage::SameWaves), so a wave that comes to the oil's edge runs on through it. The other picture is
// FleetSwell::MakeLace's (red: a net whose shares are even; green: fine bubbles; alpha: slow patches).

struct SeaOilFns
{
	float2 Two(float X, float Y) { return float2(X, Y); }
	float Ease(float A, float B, float X)
	{
		float T = saturate((X - A) / (B - A));
		return T * T * (3.0f - 2.0f * T);
	}
	float3 Mix(float3 A, float3 B, float K) { return A * (1.0f - K) + B * K; }
	float Share(float3 A, float3 B) { return A.x * B.x + A.y * B.y + A.z * B.z; }

	// One of the sea's readings of its ripples, as M_StageSea takes it: which way the water leans under it. Way: its heading over its
	// length (east, north, one over metres), how many of its lengths it goes a second, how much it leans the water. Second: 0 the
	// picture's first set of slopes, 1 its second.
	float2 Wave(float2 At, float2 Gx, float2 Gy, float4 Way, float Second, float Now, FS_TEXTURE(Ripples))
	{
		float4 Is = FS_READ(Ripples, Two(At.x * Way.x + At.y * Way.y - Now * Way.z, At.x * Way.y - At.y * Way.x), Two(Gx.x * Way.x + Gx.y * Way.y, Gx.x * Way.y - Gx.y * Way.x), Two(Gy.x * Way.x + Gy.y * Way.y, Gy.x * Way.y - Gy.y * Way.x));
		float On = (lerp(Is.x, Is.z, Second) * 2.0f - 1.0f), Aside = (lerp(Is.y, Is.w, Second) * 2.0f - 1.0f);
		float Leans = Way.w / max(sqrt(Way.x * Way.x + Way.y * Way.y), 1e-7f);
		return Two((Way.x * On + Way.y * Aside) * Leans, (Way.y * On - Way.x * Aside) * Leans);
	}

	// How much of the sky a face gives back (x) and how near the horizon that sky is (y: 1 at it), as M_StageSea reckons it: the
	// face leans toward the eye by Tilt (radians), which looks down on the sea by Low (the sine); Least: what it gives back straight on.
	float2 Mirror(float Low, float Tilt, float Bend, float Least)
	{
		float Graze = min(max(Low + Tilt, 0.002f), 1.5f), Rise = max(Low + 2.0f * Tilt, 0.0f) / Bend;
		float Slant = saturate(1.0f - Graze * (1.0f - Graze * Graze / 6.0f));
		return Two(Least + (1.0f - Least) * Slant * Slant * Slant * Slant * Slant, 1.0f / (1.0f + Rise * Rise));
	}

	// One point of the oil: the light it sends the eye, and how much of the sea under it that hides. At: metres on the sea, Gx and
	// Gy how it runs across the picture. Mark: thick oil, thin sheen, how long it has lain, how much of all of it. ToEye and
	// ToSun: unit ways, east, north and up. Wind: the way it blows (a unit way) and how hard (1: eight metres a second).
	// Mirrors: the sky at the horizon, Upper: the sky higher up, Glare: the sun's light. Tilts: how far the sea's rough face leans to
	// the eye, how much less of that the more one looks down on it, over how many radians the sky darkens, how much of their lean the
	// waves keep here (they fold far off). SwellA to RippleB: the sea's own six readings.
	float3 Lay(float2 At, float2 Gx, float2 Gy, float4 Mark, float3 ToEye, float3 ToSun, float3 Wind, float Now, float3 Mirrors, float3 Upper, float3 Glare, float4 Tilts, float4 SwellA, float4 SwellB, float4 ChopA, float4 ChopB, float4 RippleA, float4 RippleB, FS_TEXTURE(Lace), FS_TEXTURE(Ripples), FS_OUT(float) Hides)
	{
		float3 Shows = float3(0.0f, 0.0f, 0.0f);
		float Much = saturate(Mark.w), Thick = saturate(Mark.x), Thin = saturate(Mark.y);
		Hides = 0.0f;
		FS_BRANCH if (max(Thick, Thin) * Much > 0.004f)
		{
			float Most = max(max(sqrt(Gx.x * Gx.x + Gx.y * Gx.y), sqrt(Gy.x * Gy.x + Gy.y * Gy.y)), 1e-4f);
			// The waves under it, the water's own.
			float2 Long = Wave(At, Gx, Gy, SwellA, 0.0f, Now, FS_GIVEN(Ripples)) + Wave(At, Gx, Gy, SwellB, 1.0f, Now, FS_GIVEN(Ripples));
			float2 Chop = Wave(At, Gx, Gy, ChopA, 0.0f, Now, FS_GIVEN(Ripples)) + Wave(At, Gx, Gy, ChopB, 1.0f, Now, FS_GIVEN(Ripples));
			float2 Small = Wave(At, Gx, Gy, RippleA, 0.0f, Now, FS_GIVEN(Ripples)) + Wave(At, Gx, Gy, RippleB, 1.0f, Now, FS_GIVEN(Ripples));
			// (the place along the wind and across it, drifting with the oil)
			float Down = At.x * Wind.x + At.y * Wind.y - 0.24f * Wind.z * Now, Over = At.y * Wind.x - At.x * Wind.y;
			float2 Dx = Two(Gx.x * Wind.x + Gx.y * Wind.y, Gx.y * Wind.x - Gx.x * Wind.y), Dy = Two(Gy.x * Wind.x + Gy.y * Wind.y, Gy.y * Wind.x - Gy.x * Wind.y);
			// (four sizes, none of which goes into another: broad patches, which pull the next about; streaks down the wind; rags of some
			// metres; threads and holes of a hand's breadth to a stride, near the eye only)
			float4 Wide = FS_READ(Lace, Two(Down * 0.0023f + 0.13f, Over * 0.0047f), Two(Dx.x * 0.0023f, Dx.y * 0.0047f), Two(Dy.x * 0.0023f, Dy.y * 0.0047f));
			float2 Pulled = Two(Down + 60.0f * Wide.w, Over + 26.0f * Wide.w + 9.0f * Wide.x);
			float4 Drawn = FS_READ(Lace, Two(Pulled.x * 0.0071f, Pulled.y * 0.0193f), Two(Dx.x * 0.0071f, Dx.y * 0.0193f), Two(Dy.x * 0.0071f, Dy.y * 0.0193f));
			float4 Rags = FS_READ(Lace, Two(Pulled.x * 0.0317f + 0.31f, Pulled.y * 0.0710f), Two(Dx.x * 0.0317f, Dx.y * 0.0710f), Two(Dy.x * 0.0317f, Dy.y * 0.0710f));
			float Close = saturate(1.5f - Most * 5.0f);
			float2 Threads = Two(0.5f, 0.5f);
			FS_BRANCH if (Close > 0.0f)
			{
				float4 Is = FS_READ(Lace, Two(Down * 0.137f + 0.21f * Rags.w, Over * 0.251f), Two(Dx.x * 0.137f, Dx.y * 0.251f), Two(Dy.x * 0.137f, Dy.y * 0.251f));
				Threads = Two(lerp(0.5f, Is.x, Close), lerp(0.5f, Is.y, Close));
			}
			// (the waves have a hand in where it tears: it gathers on their backs, so its edge follows them)
			float Backs = (Chop.x + 1.6f * Small.x) * Wind.x + (Chop.y + 1.6f * Small.y) * Wind.y;
			float Net = 0.20f * Wide.w + 0.20f * Drawn.w + 0.18f * Drawn.x + 0.25f * Rags.x + 0.17f * Threads.x;
			Net = saturate((Net - 0.5f) * 2.2f + 0.5f + 1.2f * Backs);
			// What lies here. Its edge is as crisp as the picture can show it.
			float Edge = 0.022f + 0.10f * saturate(Most * 0.35f);
			float Lies = Thick * 1.16f - 0.06f - 0.90f * Net, Shimmers = Thin * 1.10f - 0.10f - 0.50f * Net;
			float Black = Ease(-Edge, Edge, Lies) * Much, Deep = saturate(Lies * 5.0f), Sheen = Ease(-2.0f * Edge, 2.0f * Edge, Shimmers) * Much;
			float Oil = Black * lerp(0.80f, 0.985f, Deep), Skin = Sheen * lerp(0.30f, 0.62f, saturate(Shimmers * 2.2f)) * (1.0f - Oil);
			// The face it shows: the long waves whole, the short ones less under a sheen and less again under thick oil.
			float2 Lean = (Long + Chop * lerp(1.0f, 0.90f, Black) + Small * lerp(0.66f, 0.95f, Black * Deep)) * Tilts.w;
			float Low = max(ToEye.z, 0.0f), Flat = max(sqrt(ToEye.x * ToEye.x + ToEye.y * ToEye.y), 0.2f);
			float Toward = (Lean.x * ToEye.x + Lean.y * ToEye.y) / Flat, Rough = max(Tilts.x - Low * Tilts.y, 0.0f);
			float2 OnOil = Mirror(Low, 0.50f * Rough + 0.95f * Toward, Tilts.z, 0.042f), OnSkin = Mirror(Low, 0.72f * Rough + 0.80f * Toward, Tilts.z, 0.026f);
			float Day = 0.3f * Mirrors.x + 0.6f * Mirrors.y + 0.1f * Mirrors.z;
			float3 Gloss = Mix(Upper, Mirrors, OnOil.y) * (OnOil.x * (lerp(1.7f, 1.9f, Deep) + 2.2f * Low));
			float3 Calm = Mix(Upper, Mirrors, OnSkin.y) * (OnSkin.x * (1.9f + 2.4f * Low));
			// (the sun on it: every wavelet's own glint, sharp near the eye, broader where many share a point)
			float3 Up = normalize(float3(Lean.x, Lean.y, 1.0f)), Half = normalize(ToEye + ToSun);
			float Faces = saturate(Share(Up, Half)), Fold = saturate(Most * 0.7f);
			float Glints = pow(Faces, lerp(1500.0f, 180.0f, Fold)) * lerp(2.6f, 0.36f, Fold) + pow(Faces, 70.0f) * 0.05f;
			// (thick oil: black, brown where it thins out and in the streaks and curds the sea has beaten into it; a wave's side to the
			// sun lighter than its other)
			float Curds = Ease(0.50f, 0.86f, 0.30f * Drawn.x + 0.40f * Rags.x + 0.30f * Threads.x + 0.9f * Backs) * 0.62f;
			float Lit = saturate(0.55f + 0.35f * Threads.y + 3.2f * (Lean.x * ToSun.x + Lean.y * ToSun.y));
			float3 Body = Mix(float3(0.0560f, 0.0330f, 0.0140f), float3(0.0125f, 0.0112f, 0.0108f), Deep * (1.0f - Curds)) * (Day * Lit * Lit);
			float3 Tar = Body + Gloss + Glare * Glints;
			// (the sheen: the sea's own dark under a smoother face; at its rim, near the eye, the colours of a film so thin, one after another)
			float Rim = Ease(0.0f, 0.06f, Shimmers) * (1.0f - Ease(0.16f, 0.42f, Shimmers)) * saturate(1.4f - Most * 0.9f), Film = Shimmers * 20.0f + 2.0f * Rags.y;
			float3 Rainbow = float3(0.5f + 0.5f * cos(Film), 0.5f + 0.5f * cos(Film - 2.1f), 0.5f + 0.5f * cos(Film - 4.2f));
			float3 Film3 = Calm + float3(0.2100f, 0.2380f, 0.2440f) * (Day * Lit * (0.5f + 0.5f * saturate(6.0f * Low))) + Glare * (0.8f * Glints) + Rainbow * (0.36f * Rim * Day);
			Hides = Oil + Skin;
			Shows = (Tar * Oil + Film3 * Skin) * (1.0f / max(Hides, 1e-3f));
		}
		return Shows;
	}
};
