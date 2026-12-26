// THE RIVER'S WATER ON THE CHIP (release 2, the row "riverwater"; Brian, 24 December 2026: "Make it look great"): the one
// text that M_LandRiver's Custom node holds (Tools/build_content.py, build_land_river) and that the cloud's painter
// (Tools/land_field/land_field_picture.cpp) compiles as C++ through Tools/fleet_sea/chip.h's stand-ins, so that the river
// seen in the cloud's pictures is the river the Mac draws. The common part of C++ and HLSL only: float to float4 by name
// (.x, no .xyz), the plain functions, fixed loops, one struct. Pictures are read through LR_READ, LR_READ_AT and LR_READ_LOD,
// which each side defines; LR_BRANCH before an if asks the chip to skip what it leaves out.
//
// The battle has no mirror of its own (no screen-space reflections, and its sky light is the table's), so what the water
// mirrors is worked out here: the ray turned up off the ripples is followed over two pictures of the river's banks
// (LandField's MapRiver: how high the ground, the trees, the houses and the bridges stand over the water, and their
// colours), and where it meets nothing it shows the sky. Places are the field's metres: x east, y north, z up.
//   Place   where the pictures' first pixel begins (x, y), and 1 over their whole width and height
//   Wind    how strong the small ripples are, how strong the slow ones, the current's pace (metres a second), the time
//   Sun     toward the sun (x, y, z), and how much of what stands there is lit where the sun does not reach
//   Key     the sun's light on what faces it, as the picture's light (linear), and how many metres short of 31.875 the
//           tallest thing on the banks stays (0: nothing said)
//   Shade   the sky's light on what stands there, the same way, and 0
//   Low     the sky at the horizon, and how fast it falls off with height
//   High    the sky higher up, and how much of the mirror is kept
//   Clouds  the film sky over it (Battle/LandDome): 1 when its picture is there, how far the wind has turned it (a share of
//           the round), and 1 when it hangs the other way round
//   CloudSun, CloudSky  the sun's and the sky's light on its clouds, and the powers M_LandFilmSky takes of the sun's share
//           and of the clear air
//   Deep    deep water's own colour, and how fast the bed is lost (1 over metres)
//   Mud     the bed's colour under shallow water, and how much ice the winter has laid along the edge (0 to 1)
struct LandRiverFns
{
	float2 Two(float X, float Y) { return float2(X, Y); }
	float Ease(float A, float B, float X)
	{
		float T = saturate((X - A) / (B - A));
		return T * T * (3.0f - 2.0f * T);
	}
	float3 Mixed(float3 A, float3 B, float T) { return A + (B - A) * T; }
	float3 By(float3 A, float3 B) { return float3(A.x * B.x, A.y * B.y, A.z * B.z); }
	float Dots(float3 A, float3 B) { return A.x * B.x + A.y * B.y + A.z * B.z; }
	float Part(float X) { return X - floor(X); }
	// (a paint kept as the eye sees it, sRGB, as light)
	float Linear(float X) { return X * (X * (X * 0.305306f + 0.682171f) + 0.012523f); }

	// ---- The ripples: two sets of slopes in one picture, carried down the river. A picture that is dragged along a bending
	// river tears, so each set is read twice, half a beat apart, each read fading out before it has gone far.

	float2 Slopes(float2 At, float2 Gx, float2 Gy, float2 Run, float Pace, float Time, float Size, float Turn, float Second, LR_TEXTURE(Ripples))
	{
		float Beat = 9.0f, T = Time / Beat + Turn;
		float A = Part(T), B = Part(T + 0.5f), Share = abs(1.0f - 2.0f * A);
		float Ka = floor(T) * 0.37f, Kb = floor(T + 0.5f) * 0.37f + 0.5f, K = 1.0f / Size, Go = Pace * Beat;
		// (the picture turned a little, so that its own rows never lie along the field's)
		float2 P = Two(At.x * 0.819f + At.y * 0.574f, At.y * 0.819f - At.x * 0.574f), R = Two(Run.x * 0.819f + Run.y * 0.574f, Run.y * 0.819f - Run.x * 0.574f);
		float2 X = Two(Gx.x * 0.819f + Gx.y * 0.574f, Gx.y * 0.819f - Gx.x * 0.574f) * K, Y = Two(Gy.x * 0.819f + Gy.y * 0.574f, Gy.y * 0.819f - Gy.x * 0.574f) * K;
		float4 U = LR_READ(Ripples, Two((P.x - R.x * Go * (A - 0.5f)) * K + Ka, (P.y - R.y * Go * (A - 0.5f)) * K + Ka * 1.7f), X, Y);
		float4 V = LR_READ(Ripples, Two((P.x - R.x * Go * (B - 0.5f)) * K + Kb, (P.y - R.y * Go * (B - 0.5f)) * K + Kb * 1.7f), X, Y);
		float Ux = Second > 0.5f ? U.z : U.x, Uy = Second > 0.5f ? U.w : U.y, Vx = Second > 0.5f ? V.z : V.x, Vy = Second > 0.5f ? V.w : V.y;
		// (two unlike pictures laid half over each other are flatter than either: made up for)
		float Up = 1.0f / sqrt(Share * Share + (1.0f - Share) * (1.0f - Share));
		float2 S = Two(((Vx - 0.502f) * Share + (Ux - 0.502f) * (1.0f - Share)) * Up * 2.0f, ((Vy - 0.502f) * Share + (Uy - 0.502f) * (1.0f - Share)) * Up * 2.0f);
		return Two(S.x * 0.819f - S.y * 0.574f, S.y * 0.819f + S.x * 0.574f);
	}

	// (how the water leans at a place: its slope east and north, then how much of the small ripples is too fine for the picture
	// there, 0 to 1. Wide: a point's width there, metres; In: how far in from the edge; Gust: how ruffled the wind has it)
	float4 Lean(float2 At, float2 Gx, float2 Gy, float Wide, float2 Run, float In, float4 Wind, LR_TEXTURE(Ripples))
	{
		// (the wind lies on it in patches some 40 to 90 metres across, that wander; glass between them, and under the banks)
		float4 Patch = LR_READ(Ripples, Two(At.x * 0.0117f + Wind.w * 0.0040f, At.y * 0.0117f + Wind.w * 0.0023f), Gx * 0.0117f, Gy * 0.0117f);
		float Gust = Ease(-0.16f, 0.24f, (Patch.x - 0.502f) + 0.6f * (Patch.w - 0.502f)) * Ease(0.4f, 5.0f, In);
		float2 Slow = Slopes(At, Gx, Gy, Run, Wind.z, Wind.w, 11.0f, 0.0f, 0.0f, LR_PASS(Ripples));
		float2 Fine = Slopes(At, Gx, Gy, Run, Wind.z * 1.25f, Wind.w, 3.1f, 0.31f, 1.0f, LR_PASS(Ripples));
		float Calm = Ease(0.0f, 1.6f, In), Small = Wind.x * (0.22f + 0.78f * Gust) * Calm, Big = Wind.y * (0.55f + 0.45f * Gust) * (0.35f + 0.65f * Calm);
		float Lost = saturate((Wide - 0.03f) / 0.25f);
		return float4(Slow.x * Big + Fine.x * Small, Slow.y * Big + Fine.y * Small, Lost * Small, Gust);
	}

	// ---- What is mirrored.

	// (the ray's way off the leaning water; seen flat along it, the slopes that face the eye are the ones seen, so the mirror
	// looks higher than a pane of glass would: Rough is the ripples too fine to draw)
	float3 Turned(float3 Ray, float4 Slope)
	{
		float3 N = normalize(float3(-Slope.x, -Slope.y, 1.0f));
		float Along = Dots(Ray, N);
		float3 R = Ray - N * (2.0f * Along);
		return normalize(float3(R.x, R.y, max(R.z, 0.0f) * 0.94f + 0.012f + 0.35f * Slope.z + 0.06f * abs(R.z - abs(Ray.z))));
	}

	// (the open sky, without its clouds)
	float3 Sky(float3 Way, float4 Low, float4 High)
	{
		float T = exp(-max(Way.z, 0.0f) * Low.w);
		return float3(High.x + (Low.x - High.x) * T, High.y + (Low.y - High.y) * T, High.z + (Low.z - High.z) * T);
	}

	// (the clouds of the film sky, as M_LandFilmSky lights them, laid over the open sky: Dome is its picture, clockwise from
	// the sun and down from overhead, low sky large; read a little soft, as moving water shows it)
	float3 Clouded(float3 Way, float3 Open, float4 Sun, float4 Low, float4 Clouds, float4 CloudSun, float4 CloudSky, LR_TEXTURE(Dome))
	{
		float Round = Part((atan2(Way.x, Way.y) - atan2(Sun.x, Sun.y)) * 0.1591549f - Clouds.y);
		float High = asin(saturate(Way.z)) * 57.29578f, Up = 0.5f * (sqrt(1.0f + High * 0.0888889f) - 1.0f);
		float4 C = LR_READ_LOD(Dome, Two(Clouds.z > 0.5f ? 1.0f - Round : Round, 1.0f - Up), 2.0f);
		float Lit = pow(max(C.x * C.x * 4.0f, 0.0001f), CloudSun.w), Shaded = C.y * C.y, Clear = pow(max(C.z, 0.0001f), CloudSky.w);
		float3 Own = Mixed(float3(Low.x, Low.y, Low.z), float3(CloudSun.x * Lit + CloudSky.x * Shaded, CloudSun.y * Lit + CloudSky.y * Shaded, CloudSun.z * Lit + CloudSky.z * Shaded), Clear);
		return Mixed(Open, Own, saturate(C.w * Ease(0.35f, 2.0f, High) * Clouds.x));
	}

	// (a grain that lies still on the water, for Stands' first step)
	float Grain(float2 At) { return Part(abs(sin(At.x * 127.1f + At.y * 311.7f)) * 437.585f); }

	// (how many metres round a place nothing stands, by what the banks' picture says there: where nothing stands on a place, its
	// blue says that and not where the thing on it begins)
	float Clear(float4 Lie) { return Lie.y > 0.0f ? 0.0f : Lie.z * 127.5f; }

	// (the banks, the trees, the houses and the bridges, from the ray's first metre to its last: their light, and how much of
	// the ray they stop. Shake, 0 to 1: a grain that hides the steps. Free: Clear of the water it comes from. A step that ends
	// where nothing stands, or over the tallest thing there is, is taken without looking: it can meet nothing)
	float4 Stands(float2 From, float3 Way, float Shake, float Free, float4 Place, float4 Sun, float4 Key, float4 Shade, LR_TEXTURE(Lies), LR_TEXTURE(Looks))
	{
		float Flat = max(sqrt(Way.x * Way.x + Way.y * Way.y), 0.0001f), Climb = max(Way.z, 0.0f) / Flat;
		float2 Go = Two(Way.x / Flat, Way.y / Flat);
		float3 Got = float3(0.0f, 0.0f, 0.0f);
		float Left = 1.0f, Step = 0.9f, Far = 0.5f + Shake * Step;
		// (how the sun finds a face turned to the water there)
		float Faces = saturate(-(Go.x * Sun.x + Go.y * Sun.y) * 0.80f + 0.42f * Sun.z), Tallest = 31.875f - Key.w;
		for (int K = 0; K < 18; K++)
		{
			LR_BRANCH
			if (Far < Free)
			{
				Far = Far + Step;
				Step = Step * 1.17f;
			}
			else if (Left > 0.02f && Climb * Far < Tallest)
			{
				float2 Uv = Two((From.x + Go.x * Far - Place.x) * Place.z, (From.y + Go.y * Far - Place.y) * Place.w);
				float4 L = LR_READ_AT(Lies, Uv);
				float Top = L.y * 31.875f, Under = L.z * 31.875f, High = Climb * Far, Soft = 0.25f + 0.5f * Step * Climb;
				float Stops = saturate((Top - High) / Soft) * saturate((High - Under) / Soft + 1.0f) * Ease(0.0f, 0.3f, Top);
				Stops = Stops * saturate(min(min(Uv.x, 1.0f - Uv.x), min(Uv.y, 1.0f - Uv.y)) * 40.0f);
				LR_BRANCH
				if (Stops > 0.004f)
				{
					float4 C = LR_READ_AT(Looks, Uv);
					// (a tall thing is dark low down, where its own crown shades it)
					float Tall = Ease(2.5f, 6.0f, Top), Upper = saturate(High / max(Top, 0.5f));
					float Lit = Faces * (1.0f - Tall * (0.75f - 0.75f * Upper)) + Sun.w * 0.2f, Open = 1.0f - Tall * (0.74f - 0.42f * Upper);
					float3 Paint = float3(Linear(C.x), Linear(C.y), Linear(C.z));
					float3 Light = float3(Key.x * Lit + Shade.x * Open, Key.y * Lit + Shade.y * Open, Key.z * Lit + Shade.z * Open);
					Got = Got + By(Paint, Light) * (Left * Stops);
					Left = Left * (1.0f - Stops);
				}
				Free = Far + Clear(L);
				Far = Far + Step;
				Step = Step * 1.17f;
			}
		}
		return float4(Got.x, Got.y, Got.z, 1.0f - Left);
	}

	// ---- The water itself.

	// (how much is mirrored: little looking down into it, nearly all along it, and less where fine ripples break it up)
	float Mirrors(float3 Ray, float4 Slope)
	{
		float3 N = normalize(float3(-Slope.x, -Slope.y, 1.0f));
		float C = saturate(-Dots(Ray, N)), T = 1.0f - C, T2 = T * T;
		return 0.021f + 0.979f * T2 * T2 * T / (1.0f + 9.0f * Slope.z);
	}

	// (ice along the edge, a ragged shelf some 2 to 6 metres wide: how many metres in from the shelf's rim a place lies, below
	// nothing on open water)
	float Iced(float2 At, float In, float Much, LR_TEXTURE(Ripples))
	{
		float Rim = -9.0f;
		LR_BRANCH
		if (Much > 0.01f)
		{
			float4 N = LR_READ_LOD(Ripples, Two(At.x * 0.0213f, At.y * 0.0213f), 2.0f);
			Rim = 4.0f * Much + 7.0f * (N.x - 0.502f) + 3.0f * (N.w - 0.502f) - In;
		}
		return Rim;
	}

	// (the ice's own colour, Far metres in from its rim: bare, wet and dark at the rim and where the wind has swept it, snow
	// on the rest; the fourth number: how much of it is snow)
	float4 IceLooks(float2 At, float Far, LR_TEXTURE(Ripples))
	{
		float4 Wide = LR_READ_LOD(Ripples, Two(At.x * 0.041f + 0.31f, At.y * 0.041f + 0.17f), 2.0f);
		float4 Fine = LR_READ_LOD(Ripples, Two(At.x * 0.23f, At.y * 0.23f), 1.0f);
		float Snow = Ease(0.05f, 0.95f, Far + 2.6f * (Fine.x - 0.502f)) * (1.0f - 0.75f * Ease(0.06f, 0.16f, Wide.y - 0.502f + 0.3f * (Fine.w - 0.502f)));
		float3 Own = Mixed(float3(0.13f, 0.17f, 0.18f), float3(0.60f, 0.64f, 0.69f), Snow) * (1.0f + 0.5f * (Fine.y - 0.502f));
		return float4(Own.x, Own.y, Own.z, Snow);
	}

	// ---- A rice field under water (Battle/LandAsia): still, a hand deep, the young rice standing in it in its rows.

	// (how much of the water the rice hides from the eye: Leaf, its leaf over a square metre of ground; the flatter one looks,
	// the more. Rows: which way they run; Wide: a point's width there, metres. As much of the sky it hides from the water)
	float Canopy(float2 At, float2 Rows, float Leaf, float3 Ray, float Wide, LR_TEXTURE(Ripples))
	{
		// (it takes better in one corner of a plot than in the next, and here and there a hill has failed)
		float4 Broad = LR_READ_LOD(Ripples, Two(At.x * 0.0131f, At.y * 0.0131f), 1.0f);
		float4 Close = LR_READ_LOD(Ripples, Two(At.x * 0.071f + 0.37f, At.y * 0.071f + 0.11f), 1.0f);
		float Takes = max(0.15f, 1.0f + 1.5f * (Broad.x - 0.502f) + 1.3f * (Close.w - 0.502f));
		float Row = cos((At.y * Rows.x - At.x * Rows.y) * 20.944f) * saturate(1.4f - Wide / 0.07f);
		float Hides = 1.0f - exp(-0.55f * Leaf * Takes * (1.0f + 0.6f * Row) / max(-Ray.z, 0.045f));
		return Hides;
	}
	// (and how much of that the water's own ink has to draw: round the eye the plants stand there themselves)
	float Drawn(float Far)
	{
		return Ease(26.0f, 60.0f, Far);
	}
	float Rice(float2 At, float2 Rows, float Leaf, float3 Ray, float Wide, float Far, LR_TEXTURE(Ripples))
	{
		return Canopy(At, Rows, Leaf, Ray, Wide, LR_PASS(Ripples)) * Drawn(Far);
	}

	// (the young rice's own colour: the tops lighter and yellower than what lies deep in it, seen between them from above)
	float3 RiceLooks(float2 At, float3 Ray, float Shade1, LR_TEXTURE(Ripples))
	{
		float4 N = LR_READ_LOD(Ripples, Two(At.x * 0.031f, At.y * 0.031f), 1.0f);
		float3 Own = Mixed(float3(0.057f, 0.112f, 0.019f), float3(0.098f, 0.146f, 0.028f), saturate(1.0f + Ray.z + 1.2f * (N.y - 0.502f)));
		return Own * Shade1;
	}
	// (the light and dark in it: the dark between its rows, and hills that stand higher than the next. A plot grown shut is
	// velvet, not paint. It goes where a pixel spans too much of it: Wide, a point's width over the ground the way it spans least)
	float RiceGrain(float2 At, float2 Rows, float3 Ray, float Wide, LR_TEXTURE(Ripples))
	{
		float Long = Wide / max(-Ray.z, 0.08f);
		float4 Hills = LR_READ_LOD(Ripples, Two(At.x * 0.19f + 0.53f, At.y * 0.19f + 0.29f), 2.0f);
		float4 Drifts = LR_READ_LOD(Ripples, Two(At.x * 0.047f + 0.11f, At.y * 0.047f + 0.73f), 1.0f);
		float Row = cos((At.y * Rows.x - At.x * Rows.y) * 20.944f) * saturate(1.5f - Long / 0.11f);
		return 1.0f + 0.16f * Row + 1.1f * (Hills.w - 0.502f) * saturate(1.5f - Long / 0.5f) + 0.45f * (Drifts.y - 0.502f);
	}

	// (its own colour, lit by the engine's lamps: the bed near the edge, then the silt it carries)
	float3 Body(float Depth, float4 Deep, float4 Mud, float4 Slope)
	{
		float Lost = 1.0f - exp(-max(Depth, 0.0f) * Deep.w);
		return Mixed(float3(Mud.x, Mud.y, Mud.z), float3(Deep.x, Deep.y, Deep.z), Lost) * (1.0f - 0.10f * Slope.w);
	}

	// (the same in a rice field, whose water stands for months: green with algae over its mud. The river's brown silt between so
	// much green read as mauve. Own: the plot's own light and dark)
	float3 Paddy(float3 Own1, float Own)
	{
		float Of = 2.4f * Own;
		return float3(Own1.x * 0.80f * Of, Own1.y * 1.02f * Of, Own1.z * 0.92f * Of);
	}
};
