// UNDER THE SEA ON THE CHIP (the owner, 26 December 2026: "views of submarines underwater attacking as well as depth charges"):
// the one text that the material M_SeaUnder's Custom node holds (Tools/build_content.py, build_sea_under) and that the cloud's
// picture maker (Tools/sea_under/look.cpp) compiles as C++ through stand-ins for the shader's types (Tools/fleet_sea/chip.h),
// so that the water seen in the cloud's pictures is the water the Mac draws. The common part of C++ and HLSL only: float to
// float4 by name (.x, no .xyz), int, the plain functions, fixed loops, one struct. Pictures are read through FS_READ_AT.
//
// It is laid over the finished picture while the eye is under the water, and paints all of it: what stands in the picture is
// lit afresh as the sea lights it (its own paint and facing are all that is taken of it), the sea's face is drawn from below
// where the way of the eye meets it first, and the water between is filled in, with the sun's shafts, the shade that a hull
// throws down through them, the light of a burst, and every cloud of bubbles.
//
// Places are metres from the point of the still sea over the eye: x east, y north, z up. The numbers of a frame
// (Battle/SeaUnderFilm.cpp sets them):
//   Eye     how deep the eye is, the battle's clock, how far the water lets it see (5 in the hundred left), the day (0 to 1)
//   Sun     toward the sun as it stands under the water (east, north, up), and its strength
//   Murk    the light the water gives back at the face (red, green, blue), and the sky's own light through the face
//   Takes   how much of each colour the water takes over a metre going down (red, green, blue), and how much of the light
//           comes in shafts
//   Lain    the eye's place on the sea, for patterns that must not go along with it (east, north), the ripples' height, and
//           how many clouds there are
//   HullNa  a hull that throws a shade: its middle (east, north, up), half its length (0: none)
//   HullNb  the way its bow points (east, north), half its beam, and 1 for a ship on the face (her foam is seen from below)
//   BlowN   a burst's light: its place, and its strength
//   Clouds  a picture 32 points a side of which three rows are used, a column a cloud, the farthest first: one end (east, north, up) and how wide it is there;
//           the other end; how thick, its own luck, how dark (0 froth, 1 oil), how much of it is single bubbles
struct SeaUnderFns
{
	float2 Two(float X, float Y) { return float2(X, Y); }
	float Dot(float3 A, float3 B) { return A.x * B.x + A.y * B.y + A.z * B.z; }
	float Long(float3 A) { return sqrt(max(Dot(A, A), 1e-12f)); }
	float Ease(float A, float B, float X)
	{
		float T = saturate((X - A) / (B - A));
		return T * T * (3.0f - 2.0f * T);
	}
	float3 Each(float3 A, float3 B) { return float3(A.x * B.x, A.y * B.y, A.z * B.z); }
	float3 Fade(float3 A, float Far) { return float3(exp(-A.x * Far), exp(-A.y * Far), exp(-A.z * Far)); }
	float Level(float Much, float Points) { return max(log2(max(Much * Points, 1e-5f)), 0.0f); }

	// (how much of each colour is lost over a metre of the eye's way: the red goes first, so far things are green, then only the water's own colour)
	float3 Thick(float4 Eye) { float S = 2.9957f / max(Eye.z, 1.0f); return float3(S * 1.35f, S, S * 1.08f); }
	// (the day's light left at a depth)
	float3 Down(float Depth, float4 Takes) { return float3(exp(-Takes.x * max(Depth, 0.0f)), exp(-Takes.y * max(Depth, 0.0f)), exp(-Takes.z * max(Depth, 0.0f))); }

	// The sun's light at a place, broken up by the waves over it (1 in the mean). The picture holds true ones: light sent down
	// through a rippled face and caught on a floor. Two of them drift over each other, and only where both are bright is there a line.
	float Net(float3 At, float4 Eye, float4 Sun, float4 Lain, float Points, FS_TEXTURE(Nets))
	{
		float Depth = max(-At.z, 0.0f), Aside = Depth / max(Sun.z, 0.35f);
		float2 On = Two(At.x + Lain.x + Sun.x * Aside, At.y + Lain.y + Sun.y * Aside);
		float Lod = Level(Points / 9.0f, 512.0f) + Ease(2.0f, 40.0f, Depth) * 1.6f;
		float4 A = FS_READ_AT(Nets, Two(On.x * 0.111f + Eye.y * 0.013f, On.y * 0.111f + Eye.y * 0.009f), Lod);
		float4 B = FS_READ_AT(Nets, Two(On.y * 0.0877f - Eye.y * 0.011f + 0.37f, 0.71f - On.x * 0.0877f + Eye.y * 0.012f), Lod);
		float Soft = Ease(4.0f, 34.0f, Depth);
		// (the picture holds a quarter of the light, so that its bright lines fit)
		float Sharp = min(A.x, B.x) * 5.6f, Broad = 2.0f * (A.y + B.y);
		return lerp(Sharp, Broad, Soft);
	}

	// How much of the sun a hull leaves a place (1 all of it): the way from the place to the sun, against the hull's own axis.
	float Past(float3 At, float4 Sun, float4 Ha, float4 Hb)
	{
		FS_BRANCH if (Ha.w <= 0.0f) { return 1.0f; }
		float3 Off = float3(At.x - Ha.x, At.y - Ha.y, At.z - Ha.z);
		// (closest places of two lines, the sun's way D and the hull's axis A; the axis is level and of length 1)
		float Ds = Sun.x * Hb.x + Sun.y * Hb.y, Oa = Off.x * Hb.x + Off.y * Hb.y, Od = Off.x * Sun.x + Off.y * Sun.y + Off.z * Sun.z;
		float Under = max(1.0f - Ds * Ds, 0.02f);
		float Along = clamp((Oa - Ds * Od) / Under, -Ha.w, Ha.w);
		float Up = max(Ds * Along - Od, 0.0f);
		float3 Gap = float3(Off.x + Sun.x * Up - Hb.x * Along, Off.y + Sun.y * Up - Hb.y * Along, Off.z + Sun.z * Up);
		float Miss = Long(Gap), Spread = 0.4f + 0.045f * Up;
		// (she is slimmer toward her ends)
		float Thin = Hb.z * (1.0f - 0.75f * Ease(0.55f, 1.0f, abs(Along) / Ha.w));
		// (a place on her own plates is not in her own shade: its facing says that)
		float Own = Ease(0.05f, 1.5f, Up);
		return 1.0f - Own * (1.0f - Ease(Thin - Spread, Thin + Spread, Miss)) * exp(-Up * 0.012f);
	}

	// The froth a ship on the face drives under her and leaves behind, seen from below: how white the face is there.
	float Froth(float3 At, float4 Eye, float4 Lain, float Points, float4 Ha, float4 Hb, FS_TEXTURE(Fuzz))
	{
		FS_BRANCH if (Hb.w <= 0.0f || Ha.w <= 0.0f) { return 0.0f; }
		float Ex = At.x - Ha.x, Ey = At.y - Ha.y;
		float Ahead = Ex * Hb.x + Ey * Hb.y, Aside = Ey * Hb.x - Ex * Hb.y;
		float Behind = -Ahead - Ha.w, By = abs(Aside);
		float Trail = Ease(-6.0f, 8.0f, Behind) * exp(-max(Behind, 0.0f) * 0.006f) * (1.0f - Ease(Hb.z * 0.7f + 0.02f * max(Behind, 0.0f), Hb.z * 1.4f + 0.05f * max(Behind, 0.0f), By));
		// (beside her: the bow's wave broken, thinner toward her stern)
		float T = (Ahead + Ha.w) / (2.0f * Ha.w);
		float Side = Ease(-0.02f, 0.05f, T) * (1.0f - Ease(0.97f, 1.01f, T)) * (1.0f - Ease(0.0f, 1.0f, (By - Hb.z) / (1.2f + 5.0f * (1.0f - saturate(T))))) * 0.85f;
		float Much = max(Trail, Side) * Hb.w;
		FS_BRANCH if (Much <= 0.01f) { return 0.0f; }
		float Lod = Level(Points / 14.0f, 256.0f);
		float4 A = FS_READ_AT(Fuzz, Two((At.x + Lain.x) * 0.071f, (At.y + Lain.y) * 0.071f), Lod);
		float4 B = FS_READ_AT(Fuzz, Two((At.y + Lain.y) * 0.23f + 0.3f, (At.x + Lain.x) * 0.23f + Eye.y * 0.02f), Level(Points / 4.3f, 256.0f));
		return saturate((Much * 1.5f - 0.75f + 0.55f * (A.x - 0.5f) + 0.5f * (B.y - 0.5f)) * 2.2f + 0.5f * Much) * Much;
	}

	// The sea's face from below, where the eye's way meets it: a bright round window straight up, in which the whole sky lies
	// folded, and past its edge a mirror of the dark water below. The ripples tear that edge and set it glittering.
	float3 Face(float3 At, float3 Way, float4 Eye, float4 Sun, float4 Murk, float4 Lain, float Points, float White, FS_TEXTURE(Nets))
	{
		float Lod = Level(Points / 23.0f, 512.0f), Lod2 = Level(Points / 6.1f, 512.0f);
		float4 A = FS_READ_AT(Nets, Two((At.x + Lain.x) * 0.0435f + Eye.y * 0.021f, (At.y + Lain.y) * 0.0435f + Eye.y * 0.012f), Lod);
		float4 B = FS_READ_AT(Nets, Two((At.y + Lain.y) * 0.164f - Eye.y * 0.052f, (At.x + Lain.x) * 0.164f + Eye.y * 0.031f), Lod2);
		float Sx = ((A.z - 0.5f) * 1.5f + (B.w - 0.5f) * 0.9f) * Lain.z, Sy = ((A.w - 0.5f) * 1.5f + (B.z - 0.5f) * 0.9f) * Lain.z;
		float Up = 1.0f / sqrt(1.0f + Sx * Sx + Sy * Sy);
		float3 N = float3(-Sx * Up, -Sy * Up, Up);
		float C = clamp(Dot(Way, N), 0.02f, 1.0f);
		// (out of the water a way bends down: past 48.6 degrees off the upright none gets out)
		float Out2 = 1.0f - 1.7769f * (1.0f - C * C);
		float Co = sqrt(max(Out2, 0.0f));
		float Rs = (1.333f * C - Co) / (1.333f * C + Co), Rp = (C - 1.333f * Co) / (C + 1.333f * Co);
		float Turned = Out2 <= 0.0f ? 1.0f : saturate(0.5f * (Rs * Rs + Rp * Rp));
		// (what is finer than a point of the picture blurs the window's edge)
		Turned = lerp(Turned, 1.0f - Ease(0.50f, 0.93f, C), 0.72f + 0.2f * saturate(Points * 0.8f));
		float3 Gone = float3(1.333f * Way.x + (Co - 1.333f * C) * N.x, 1.333f * Way.y + (Co - 1.333f * C) * N.y, 1.333f * Way.z + (Co - 1.333f * C) * N.z);
		// (the sun over the sea, from its way under it)
		float3 High = float3(Sun.x * 1.333f, Sun.y * 1.333f, sqrt(max(1.0f - 1.7769f * (1.0f - Sun.z * Sun.z), 0.0025f)));
		float Near = saturate(Dot(Gone, High));
		float Blaze = pow(Near, 5.0f) * 0.8f + pow(Near, 60.0f) * 4.0f + pow(Near, 700.0f) * 30.0f;
		// (every swell is a lens: the window is bright where one gathers the light, dull where one spreads it)
		float Gathers = 0.50f + 1.5f * (A.y + B.y) + 1.1f * min(A.x, 0.6f);
		float Sky = Murk.w * (0.40f + 0.60f * Co) * Gathers;
		float3 Through = float3(Sky * (0.80f + 1.05f * Blaze * Sun.w), Sky * (1.0f + Blaze * Sun.w), Sky * (1.0f + 0.86f * Blaze * Sun.w));
		// (the mirror: the water's own light from below, a little of the net's brightness in it)
		float Shine = 0.62f + 0.5f * saturate(A.x * 2.0f) + 0.35f * (B.z - 0.5f);
		float3 Back = float3(Murk.x * Shine, Murk.y * Shine, Murk.z * Shine);
		float3 Light = Through * (1.0f - Turned) + Back * Turned;
		// (froth lets no picture through, only light: gray against the window, pale against the mirror)
		float3 Pale = float3(Murk.w * 0.34f, Murk.w * 0.42f, Murk.w * 0.41f);
		return lerp(Light, Pale, White);
	}

	// A burst's light in the water between: the whole of it along the way, in one sum.
	float Glow(float3 Way, float Far, float4 Blow, float S)
	{
		FS_BRANCH if (Blow.w <= 0.0f) { return 0.0f; }
		float B = Way.x * Blow.x + Way.y * Blow.y + Way.z * Blow.z;
		float H2 = max(Blow.x * Blow.x + Blow.y * Blow.y + Blow.z * Blow.z - B * B, 0.0f) + 5.0f, H = sqrt(H2);
		float Sum = (atan((Far - B) / H) + atan(B / H)) / H;
		return Blow.w * Sum * exp(-S * (H * 1.3f + 0.35f * max(B, 0.0f)));
	}

	// The light that the water itself gives a way as long as D: what the day sends back out of it, thinner going down.
	float3 Between(float D, float4 Murk, float3 Here, float3 S, float3 Bends)
	{
		return float3(Murk.x * Here.x * S.x * (1.0f - exp(-Bends.x * D)) / Bends.x, Murk.y * Here.y * S.y * (1.0f - exp(-Bends.y * D)) / Bends.y, Murk.z * Here.z * S.z * (1.0f - exp(-Bends.z * D)) / Bends.z);
	}

	// One cloud of bubbles against the eye's way: x how much of what is behind it hides, y how light it is, z how far off it is.
	float3 Cloud(float3 Way, float Far, float4 Eye, float4 A, float4 B, float4 C, float Fine, FS_TEXTURE(Fuzz))
	{
		// (A and B are from the eye's own place here)
		float3 Ab = float3(B.x - A.x, B.y - A.y, B.z - A.z);
		float L2 = max(Dot(Ab, Ab), 1e-4f);
		float Wd = Dot(Way, Ab), Wa = Way.x * A.x + Way.y * A.y + Way.z * A.z, Da = Ab.x * A.x + Ab.y * A.y + Ab.z * A.z;
		float Bent = max(L2 - Wd * Wd, 1e-3f * L2 + 1e-5f);
		float U = saturate((Wd * Wa - Da) / Bent);
		float3 P = float3(A.x + Ab.x * U, A.y + Ab.y * U, A.z + Ab.z * U);
		float Mid = Dot(P, Way), S = clamp(Mid, 0.15f, Far);
		float3 Off = float3(Way.x * S - P.x, Way.y * S - P.y, Way.z * S - P.z);
		// (a long one swells and draws in along its way, so that it is no pipe)
		float Way1 = (Wd * Mid - Da) / max(A.w + B.w, 0.05f), Pipe = saturate(L2 / max((A.w + B.w) * (A.w + B.w) * 9.0f, 1e-4f));
		float Swells = 1.0f + Pipe * (0.17f * sin(Way1 * 0.71f / sqrt(L2) + C.y * 43.0f) + 0.12f * sin(Way1 * 1.63f / sqrt(L2) + C.y * 19.0f));
		float R = max(lerp(A.w, B.w, U), 0.02f) * Swells, D = Long(Off) / R;
		FS_BRANCH if (D > 1.7f) { return float3(0.0f, 0.0f, 1e6f); }
		// (its tatters: noise laid along it and across it, finer and finer)
		// (the pattern lies across the eye's way: along the cloud, and aside from it)
		float3 Aim = float3(Way.y * Ab.z - Way.z * Ab.y, Way.z * Ab.x - Way.x * Ab.z, Way.x * Ab.y - Way.y * Ab.x);
		float Len = sqrt(L2), Side = Dot(Off, Aim) / Long(Aim);
		// (past an end the pattern goes on, so that a round end is torn as its middle is)
		float Along = (Wd * Mid - Da) / Len;
		// (of one size from end to end: a pattern that shrank with the width would lie in rings round a tapering one)
		float Grain = (A.w + B.w) * (1.6f - 0.5f * Pipe) + 0.6f;
		float2 At = Two(Along / Grain + C.y, Side / Grain + C.y * 3.7f);
		float Lod = Level(S * Fine / Grain, 256.0f);
		float4 N1 = FS_READ_AT(Fuzz, Two(At.x, At.y - Eye.y * 0.03f), Lod);
		float4 N2 = FS_READ_AT(Fuzz, Two(At.y * 3.1f + 0.5f, At.x * 3.1f - Eye.y * 0.05f), Lod + 1.6f);
		float Rag = 0.62f * N1.x + 0.38f * N2.x;
		float Body = exp(-1.6f * D * D);
		float Much = saturate((Body * 1.55f - (1.0f - Rag) * 1.0f) * 2.6f) * saturate(C.x);
		// (single bubbles at its edge and through it, while they are wider than a point)
		float4 N3 = FS_READ_AT(Fuzz, Two(At.x * 4.1f + 0.17f, At.y * 4.1f - Eye.y * 0.06f), Lod + 2.04f);
		float Dots = Ease(0.62f, 0.8f, N3.y) * saturate(Body * 2.6f) * C.w * saturate(C.x * 1.4f);
		Much = saturate(Much + Dots * (1.0f - Much) * 0.8f);
		// (lit from over it, and its folds in their own shade)
		float Lit = clamp(0.58f + 0.46f * Off.z / R + 1.9f * (Rag - 0.55f) + 0.3f * Dots, 0.08f, 1.6f);
		return float3(Much, Lit, S);
	}

	/**
	 * The whole of it for one point of the picture. Way: the way the eye looks (length 1). Far: metres to what stands there, a
	 * very long way where nothing does. Paint: its own colour, Facing: the way it faces, Gloss: 0 to 1. Fine: metres a point
	 * of the picture covers at one metre off. Roll: a number from 0 to 1 that changes from point to point, so that the shafts' few looks
	 * leave no steps.
	 */
	float3 Seen(float3 Way, float Far, float3 Paint, float3 Facing, float Gloss, float Fine, float Roll, float4 Eye, float4 Sun, float4 Murk, float4 Takes, float4 Lain,
		float4 Hull0a, float4 Hull0b, float4 Hull1a, float4 Hull1b, float4 Hull2a, float4 Hull2b, float4 Hull3a, float4 Hull3b,
		float4 Blow0, float4 Blow1, float4 Blow2, FS_TEXTURE(Nets), FS_TEXTURE(Fuzz), FS_TEXTURE(Clouds))
	{
		float3 S = Thick(Eye);
		float Most = Eye.z * 2.4f;
		float Meets = Way.z > 1e-4f ? Eye.x / Way.z : 1e9f;
		float D = min(min(Far, Meets), Most);
		float3 Light = float3(0.0f, 0.0f, 0.0f);
		float3 At = float3(Way.x * D, Way.y * D, Way.z * D - Eye.x);
		FS_BRANCH if (Far < Meets && Far < Most)
		{
			// (a hull, a charge, a torpedo: lit by the day over it, by the sun's net, and by a burst)
			float3 Day = Down(-At.z, Takes);
			float Points = D * Fine;
			float Top = 0.5f + 0.5f * Facing.z;
			float Soft = 0.15f + 0.85f * Top * Top;
			float Shade = Past(At, Sun, Hull0a, Hull0b) * Past(At, Sun, Hull1a, Hull1b) * Past(At, Sun, Hull2a, Hull2b) * Past(At, Sun, Hull3a, Hull3b);
			float Falls = saturate(Dot(Facing, float3(Sun.x, Sun.y, Sun.z)));
			float Lines = Net(At, Eye, Sun, Lain, Points, FS_GIVEN(Nets));
			float Beam = Falls * Lines * Shade * Sun.w * 2.1f;
			// (wet steel: the sky's window mirrored in it)
			float3 Turn = float3(Way.x - 2.0f * Dot(Way, Facing) * Facing.x, Way.y - 2.0f * Dot(Way, Facing) * Facing.y, Way.z - 2.0f * Dot(Way, Facing) * Facing.z);
			float Edge = pow(1.0f - saturate(-Dot(Way, Facing)), 4.0f);
			float Wet = Gloss * (Ease(0.45f, 0.95f, Turn.z) * (0.02f + 0.30f * Edge) + pow(saturate(Dot(Turn, float3(Sun.x, Sun.y, Sun.z))), 24.0f) * 0.55f * Lines * Shade * Sun.w);
			float Much = Murk.w * 1.45f;
			Light = float3((Paint.x * (Soft + Beam) + Wet) * Day.x * Much, (Paint.y * (Soft + Beam) + Wet) * Day.y * Much, (Paint.z * (Soft + Beam) + Wet) * Day.z * Much);
			for (int K = 0; K < 3; K = K + 1)
			{
				float4 Blow = K == 0 ? Blow0 : (K == 1 ? Blow1 : Blow2);
				float3 To = float3(Blow.x - Way.x * D, Blow.y - Way.y * D, Blow.z - Way.z * D);
				float Gap = Long(To);
				float Hits = Blow.w * saturate(Dot(To, Facing) / Gap * 0.85f + 0.15f) / (Gap * Gap + 2.0f) * exp(-S.y * Gap) * 14.0f;
				Light = Light + float3(Paint.x * Hits, Paint.y * Hits * 0.93f, Paint.z * Hits * 0.75f);
			}
		}
		else
		{
			FS_BRANCH if (Meets < Most)
			{
				float Points = D * Fine / max(Way.z, 0.08f);
				float3 On = float3(At.x, At.y, 0.0f);
				float White = Froth(On, Eye, Lain, Points, Hull0a, Hull0b, FS_GIVEN(Fuzz));
				White = max(White, Froth(On, Eye, Lain, Points, Hull1a, Hull1b, FS_GIVEN(Fuzz)));
				White = max(White, Froth(On, Eye, Lain, Points, Hull2a, Hull2b, FS_GIVEN(Fuzz)));
				White = max(White, Froth(On, Eye, Lain, Points, Hull3a, Hull3b, FS_GIVEN(Fuzz)));
				Light = Face(On, Way, Eye, Sun, Murk, Lain, Points, White, FS_GIVEN(Nets));
			}
		}

		// ---- The water between.
		float3 Left = Fade(S, D);
		float3 Here = Down(Eye.x, Takes);
		// (the way down is dark, the way up light: the water's own light thins with depth along the way too)
		float3 Bends = float3(max(S.x - Takes.x * Way.z, 0.25f * S.x), max(S.y - Takes.y * Way.z, 0.25f * S.y), max(S.z - Takes.z * Way.z, 0.25f * S.z));
		float Toward = saturate(Dot(Way, float3(Sun.x, Sun.y, Sun.z)));
		float Bright = 0.80f + 1.1f * pow(Toward, 6.0f) * Sun.w + 0.35f * Way.z;
		// (the sun's shafts and the hulls' shades through it: a few looks along the way, more of them near)
		float Reach = min(D, 46.0f), Sum = 0.0f, Weighs = 0.0f;
		for (int J = 0; J < 14; J = J + 1)
		{
			float T = (float(J) + Roll) / 14.0f;
			float Off = Reach * T * (0.35f + 0.65f * T);
			float3 P = float3(Way.x * Off, Way.y * Off, Way.z * Off - Eye.x);
			float Deep = max(-P.z, 0.0f), Aside = Deep / max(Sun.z, 0.35f);
			float2 On = Two(P.x + Lain.x + Sun.x * Aside, P.y + Lain.y + Sun.y * Aside);
			float Ray = FS_READ_AT(Fuzz, Two(On.x * 0.037f + Eye.y * 0.004f, On.y * 0.037f - Eye.y * 0.003f), 1.0f).z * FS_READ_AT(Fuzz, Two(On.y * 0.013f + 0.2f, On.x * 0.013f + Eye.y * 0.002f), 1.0f).z;
			float Shade = Past(P, Sun, Hull0a, Hull0b) * Past(P, Sun, Hull1a, Hull1b) * Past(P, Sun, Hull2a, Hull2b) * Past(P, Sun, Hull3a, Hull3b);
			float W = exp(-S.y * Off) * (0.35f + 1.3f * T);
			Sum = Sum + W * (0.25f + 0.75f * Shade) * (0.45f + 3.3f * Ray * Shade);
			Weighs = Weighs + W;
		}
		float Shafts = lerp(1.0f, Sum / max(Weighs, 1e-4f), saturate(Takes.w));
		float3 Water = Between(D, Murk, Here, S, Bends) * (Bright * Shafts);
		float Flares = Glow(Way, D, Blow0, S.y) + Glow(Way, D, Blow1, S.y) + Glow(Way, D, Blow2, S.y);
		Water = Water + float3(Flares * 0.080f, Flares * 0.105f, Flares * 0.075f);
		Light = Each(Light, Left) + Water;

		// ---- The clouds of bubbles, the farthest first, each with the water before it.
		int Count = int(Lain.w);
		for (int N = 0; N < 32; N = N + 1)
		{
			FS_BRANCH if (N >= Count) { break; }
			float Col = (float(N) + 0.5f) / 32.0f;
			float4 Ca = FS_READ_AT(Clouds, Two(Col, 0.015625f), 0.0f);
			float4 Cb = FS_READ_AT(Clouds, Two(Col, 0.046875f), 0.0f);
			float4 Cc = FS_READ_AT(Clouds, Two(Col, 0.078125f), 0.0f);
			// (cut where the eye's way ends: it lies round a hull that stands in it, and flat under the face)
			float3 One = Cloud(Way, D, Eye, Ca, Cb, Cc, Fine, FS_GIVEN(Fuzz));
			float Shown = One.x;
			FS_BRANCH if (Shown > 0.002f)
			{
				float Depth = Eye.x - Way.z * One.z;
				float3 Day = Down(Depth, Takes);
				float Flame = 0.0f;
				for (int K = 0; K < 3; K = K + 1)
				{
					float4 Blow = K == 0 ? Blow0 : (K == 1 ? Blow1 : Blow2);
					float3 To = float3(Blow.x - Way.x * One.z, Blow.y - Way.y * One.z, Blow.z - Way.z * One.z);
					float Gap2 = Dot(To, To);
					Flame = Flame + Blow.w * exp(-S.y * sqrt(Gap2)) / (Gap2 + 12.0f) * 3.6f;
				}
				// (its light comes out through the thin places between its heads)
				Flame = Flame * (0.18f + 1.1f * (1.6f - One.y) * (1.6f - One.y));
				float Pale = lerp(0.66f, 0.02f, saturate(Cc.z)) * One.y * Murk.w;
				float3 Own = float3(Pale * Day.x * 0.93f + Flame * 1.0f, Pale * Day.y + Flame * 0.86f, Pale * Day.z * 0.98f + Flame * 0.62f);
				float3 Before = Fade(S, One.z);
				float Lit = Glow(Way, One.z, Blow0, S.y) + Glow(Way, One.z, Blow1, S.y) + Glow(Way, One.z, Blow2, S.y);
				float3 Seen1 = Each(Own, Before) + Between(One.z, Murk, Here, S, Bends) * (Bright * Shafts) + float3(Lit * 0.080f, Lit * 0.105f, Lit * 0.075f);
				Light = lerp(Light, Seen1, Shown);
			}
		}
		return Light;
	}
};
