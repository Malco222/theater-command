// The skin of a ground battle's vehicles as the war leaves it (release 2, the row "armourskin"; Battle/LandArmourSkin.h).
//
// ONE TEXT, TWO COMPILERS, as Battle/LandClothChip.inl: read as it stands by Tools/build_content.py into M_LandArmour's
// Custom node (HLSL), and included by the cloud's painter and test (Tools/land_armour, C++), so the pictures made without
// the engine are made by the very text the game runs. So: floats written with an f, no swizzles but .x .y .z .w, no vector
// ?:, no references, no out parameters, no preprocessor lines, every helper before its use.
//
// What it is given for a pixel:
//   her paint there (linear), what stuff it is (Kind), and how high over the ground it is as she stands at rest (Height,
//   metres; on a wheel its hub's, on a track one for all, for they roll);
//   her own sheet (Tools/land_armour): x how near a proud edge, y how open to the light, z what runs down onto it from a
//   ledge or a bolt, w how well it holds dirt;
//   two pictures that repeat over every vehicle. "Steel": x and y the slope of the plate's tooth, z where paint gives way
//   first (Scrape: the same drawn out along her side), w a broad unevenness. "Mud": x and y the slope of caked mud, z where it lands first, w streaks down a plate.
//   (z and w are ranked: a tenth of the picture lies under 0.1, and so on, so a share asked for is the share covered.)
//   how far off the eye is (Away, by AwayOf: 0 close to her, 1 from the general's height), and
//   who she is: her own mud, dust, chips, rust, streaks, bleaching and tone, no two alike (LandArmourSkin.cpp).

struct FLandArmourSpot
{
	float3 Colour;
	float3 Slope;   // the lean of the surface in her own axes: how fast it rises along each, metres a metre
	float Rough;
	float Metal;
	float Shine;    // the engine's Specular
	float Shade;    // how much of the sky's light gets in
};

struct FLandArmour
{
	float Pad;

	float Clamp01(float V)
	{
		return clamp(V, 0.0f, 1.0f);
	}

	float Mix1(float A, float B, float W)
	{
		return A + (B - A) * W;
	}

	float3 Mix3(float3 A, float3 B, float W)
	{
		return A + (B - A) * W;
	}

	float4 Mix4(float4 A, float4 B, float W)
	{
		return A + (B - A) * W;
	}

	// 0 under From, 1 over To, soft between.
	float Soft(float From, float To, float V)
	{
		float T = clamp((V - From) / (To - From), 0.0f, 1.0f);
		return T * T * (3.0f - 2.0f * T);
	}

	// A share of a ranked picture: 1 on that share of it, with a soft edge Edge wide.
	float Share(float Ranked, float Part, float Edge)
	{
		return Soft(1.0f - Part - Edge * 0.5f, 1.0f - Part + Edge * 0.5f, Ranked) * Clamp01(Part * 40.0f);
	}

	float Is(float Kind, float Which)
	{
		if (abs(Kind - Which) < 0.5f)
		{
			return 1.0f;
		}
		return 0.0f;
	}

	// The pictures are laid on her from the two sides she faces most there. The weights of the three ways, the least of
	// them put out.
	float3 Sides(float3 Facing)
	{
		float3 A = abs(Facing);
		float Least = min(A.x, min(A.y, A.z));
		float3 W = float3(max(A.x - Least, 0.0f), max(A.y - Least, 0.0f), max(A.z - Least, 0.0f));
		W = W * W;
		W = W * W;
		return W / max(W.x + W.y + W.z, 1e-6f);
	}

	// The slope of a picture laid from one side, turned to her axes: Across and Along the axes its two ways run on.
	float3 Lean(float4 Seen, float3 Across, float3 Along)
	{
		return Across * (Seen.x * 2.0f - 1.0f) + Along * (Seen.y * 2.0f - 1.0f);
	}

	// Her facing (the world's axes) with the slope laid on it: Slope is of her own axes, so how a step to the next pixel
	// across and down climbs is worked out there, and how those steps lie in the world turns it.
	float3 Facing(float3 N, float3 AcrossAt, float3 DownAt, float3 AcrossRest, float3 DownRest, float3 Slope)
	{
		float3 PerDown = cross(DownAt, N);
		float3 PerAcross = cross(N, AcrossAt);
		float Det = dot(AcrossAt, PerDown);
		float Big = abs(Det);
		if (Big <= 1e-18f)
		{
			return N;
		}
		float3 Climb = PerDown * dot(Slope, AcrossRest) + PerAcross * dot(Slope, DownRest);
		if (Det < 0.0f)
		{
			Climb = Climb * -1.0f;
		}
		float3 Out = N * Big - Climb;
		return Out / sqrt(max(dot(Out, Out), 1e-30f));
	}

	// How far off an eye is that sees her from so many metres: 0 to 30 m she is as she is, from 90 m she is to be found.
	float AwayOf(float Metres)
	{
		return Soft(30.0f, 90.0f, Metres);
	}

	// Mine: x how high the mud reaches (metres), y how much of it, z dust, w chips.
	// Also: x rust, y streaks, z bleaching, w tone (1 as painted), and four for each seventh of her winter's whitewash
	// (LandArmourSkin.cpp Told: the row "whitewash").
	FLandArmourSpot Skin(float3 Painted, float Kind, float Height, float Up, float4 Sheet, float4 Steel, float3 SteelSlope,
		float4 Mud, float3 MudSlope, float Streak, float Scrape, float Broad, float4 Mine, float4 Also, float3 Soil, float Soot, float Rain, float Snow, float Burnt, float Away)
	{
		FLandArmourSpot Out;
		float Worn = Sheet.x;
		float Open = Sheet.y;
		float Runs = Sheet.z;
		float Holds = Sheet.w;
		float Track = Is(Kind, 1.0f);
		float Rubber = Is(Kind, 2.0f);
		float Cloth = Is(Kind, 3.0f);
		float Glass = Is(Kind, 4.0f);
		float Wood = Is(Kind, 5.0f);
		float Pipe = Is(Kind, 6.0f);
		// (8 is her marks', paint as the rest, that no whitewash covers)
		float Coat = Is(Kind, 0.0f) + Is(Kind, 8.0f);
		float Upright = 1.0f - Soft(0.35f, 0.8f, abs(Up));
		float Top = Soft(0.35f, 0.85f, Up);
		float Uneven = Broad * 0.65f + Steel.w * 0.35f;

		// The paint itself: laid thick and thin by hand, bleached where the sun lies on it, dulled everywhere.
		float Limed = floor(Also.w * 0.25f);
		float3 C = Painted * (Also.w - Limed * 4.0f);
		float Grey = C.x * 0.3f + C.y * 0.55f + C.z * 0.15f;
		C = Mix3(C, float3(Grey, Grey, Grey), 0.05f);
		// (canvas and webbing long past clean: oil, smoke and rain have browned them)
		C = Mix3(C, float3(C.x * 0.52f, C.y * 0.45f, C.z * 0.35f), 0.85f * Cloth);
		C = C * (0.56f + 0.68f * Uneven);
		float Bleach = Also.z * (0.25f + 0.75f * Top) * Soft(0.35f, 0.9f, Uneven) * (1.0f - Glass);
		C = Mix3(C, float3(Grey, Grey, Grey) * 1.25f + float3(0.010f, 0.010f, 0.008f), 0.34f * Bleach);
		float Rough = 0.86f;
		float Metal = 0.0f;
		float Shine = 0.32f;
		Rough = Mix1(Rough, 0.95f, Clamp01(Cloth + Rubber));
		Rough = Mix1(Rough, 0.22f, Glass);
		float3 Slope = SteelSlope * (0.10f + 0.10f * Cloth + 0.08f * Track);

		// Old steel, tracks and the exhaust: rust in three browns.
		float3 RustDark = float3(0.030f, 0.016f, 0.011f);
		float3 RustMid = float3(0.085f, 0.036f, 0.017f);
		float3 RustPale = float3(0.155f, 0.070f, 0.030f);
		float3 Rusty = Mix3(Mix3(RustDark, RustMid, Soft(0.2f, 0.65f, Steel.w)), RustPale, 0.55f * Soft(0.72f, 0.97f, Steel.z));
		C = Mix3(C, Rusty, 0.75f * Pipe);
		C = Mix3(C, Mix3(C, Rusty, 0.8f), Track * (0.35f + 0.5f * Soft(0.3f, 0.8f, Uneven)));

		// Grime: oil and old dirt washed into every corner, and lying in clouds on the plates.
		float Wash = Clamp01(Holds * 0.95f + 0.62f * Soft(0.46f, 0.90f, 1.0f - Uneven) * Also.y);
		float3 Oily = float3(0.017f, 0.014f, 0.011f);
		C = Mix3(C, Oily, 0.62f * Wash * (1.0f - Glass));
		Rough = Mix1(Rough, 0.72f, 0.5f * Wash * Coat);

		// Her winter's whitewash, chalk and water over the dirty paint: brushed on in strokes, thin enough for the coat to
		// show between them; rubbed off by boots, hands and branches at every proud edge and where her crew climbs, washed out
		// of the corners and off in flakes by the wet, soon gone low on her flanks, where her tracks throw the mud.
		// (most of all off her roofs and decks, and more so for an eye high over the field: her dark back is what the general
		// finds her by on the snow)
		float White = 0.0f;
		if (Limed > 0.5f)
		{
			float Over = Limed / 7.0f;
			// (a broad brush's: as fine as the rain's lines, on every upright plate, they were the grain of boards)
			float Strokes = Mix1(0.6f * Steel.w + 0.4f * Scrape, 0.30f * Streak + 0.40f * Broad + 0.30f * Steel.w, Upright);
			float Rubbed = (1.0f - Over) + 0.62f * Worn * Worn + 0.22f * Runs + 0.25f * Clamp01(1.0f - Height / 0.9f) + (0.26f + 0.34f * Clamp01(Away)) * Top + 0.08f * Clamp01(Away);
			float Flakes = 0.50f * Uneven + 0.30f * Steel.z + 0.20f * (1.0f - Strokes);
			float Left = 1.0f - Soft(-0.13f, 0.13f, Flakes - (1.0f - Clamp01(Rubbed)) * 0.86f - 0.07f);
			float Thin = (0.60f + 0.34f * Soft(0.15f, 0.7f, Strokes)) * (1.0f - 0.22f * Holds);
			float3 Chalk = float3(0.52f, 0.515f, 0.475f) * (0.72f + 0.40f * Broad) * (1.0f - 0.16f * Wash);
			White = Is(Kind, 0.0f) * (1.0f - Burnt) * Left * Thin;
			C = Mix3(C, Chalk, White);
			Rough = Mix1(Rough, 0.97f, White);
		}

		// What the rain has carried down: under ledges, bolts and hinges, and thinner from every plate's top.
		float Patch = Soft(0.30f, 0.75f, Broad);
		// (over whitewash only what comes from a ledge or a bolt, and thinner: chalk takes the water, and lines from edge to
		// edge made a white turret one of raw timber)
		float Lines = Soft(0.42f, 0.86f, Streak);
		float Down = Upright * Clamp01(Runs * (0.40f + 1.0f * Lines) + 0.85f * (1.0f - 0.9f * White) * Soft(0.58f, 0.95f, Streak) * (0.35f + 0.65f * Patch)) * Also.y;
		C = Mix3(C, C * 0.32f + Oily * 0.4f, 0.86f * Down * (1.0f - 0.45f * White) * (Coat + 0.5f * Cloth));
		float Bleeds = Down * Also.x * Soft(0.35f, 0.85f, Steel.w) * (1.0f - 0.6f * White) * Coat;
		C = Mix3(C, Mix3(RustMid, RustPale, 0.35f), 0.72f * Bleeds);

		// Chips: the paint gone on the proud edges, where boots go, and here and there on the flat; dark steel inside, a
		// rim of old primer round it, rust in the older ones.
		float Trod = Top * Soft(1.0f, 1.5f, Height);
		float Patchy = Soft(0.35f, 0.85f, Uneven);
		float Gone = Mine.w * (0.90f * Worn * Worn * Worn * (0.25f + 0.75f * Patchy) + 0.24f * Worn * Patchy + 0.010f + 0.016f * Patchy + 0.07f * Trod * Patchy);
		float Chips = (Coat + 0.6f * Wood) * (1.0f - Burnt);
		float Rim = Chips * Share(Steel.z, Clamp01(Gone * 1.35f + 0.004f), 0.05f);
		float Bare = Chips * Share(Steel.z, Clamp01(Gone), 0.035f);
		C = Mix3(C, float3(0.050f, 0.024f, 0.017f), 0.7f * Rim * Coat);
		// (long scratches along her sides, from hedges and walls)
		Bare = max(Bare, Chips * Upright * Soft(0.4f, 0.7f, Height) * Share(Scrape, 0.065f * Mine.w * Patchy, 0.02f) * 0.8f);
		float3 Naked = Mix3(float3(0.052f, 0.050f, 0.048f), RustMid, Clamp01(Also.x * 0.85f * Soft(0.3f, 0.8f, Uneven)));
		Naked = Mix3(Naked, float3(0.060f, 0.042f, 0.026f), Wood);
		C = Mix3(C, Naked, 0.92f * Bare);
		Metal = 0.45f * Bare * Coat * (1.0f - 0.7f * Also.x);
		Rough = Mix1(Rough, 0.52f + 0.3f * Also.x, Bare * Coat);
		// (a track is ground bright where it bears on the wheels and the road)
		float Ground = Track * Soft(0.55f, 1.0f, Worn) * Soft(0.25f, 0.7f, 1.0f - Steel.z);
		C = Mix3(C, float3(0.13f, 0.125f, 0.12f), 0.65f * Ground);
		Metal = Metal + 0.6f * Ground;
		Rough = Mix1(Rough, 0.42f, Ground);

		// Soot round her exhausts and vents.
		float Sooty = Clamp01(Soot * (0.75f + 0.6f * Uneven));
		C = Mix3(C, float3(0.011f, 0.010f, 0.0095f), 0.88f * Sooty);
		Rough = Mix1(Rough, 0.96f, Sooty);
		Metal = Metal * (1.0f - Sooty);

		// Dust: the field's own soil, dried pale, on all that looks up and in every corner; the rain has washed lines in it.
		// (thickest on her roofs and decks: pale tops over dark flanks are what the general finds her by from above)
		float3 Dry = Mix3(Soil, float3(1.0f, 0.93f, 0.80f) * (Soil.x * 0.3f + Soil.y * 0.55f + Soil.z * 0.15f), 0.35f) * 1.25f;
		float Low = Clamp01(1.0f - Height / 2.4f);
		float Dusty = Mine.z * (0.07f + 0.85f * Top * Soft(-0.1f, 0.7f, Uneven) + 0.30f * Low + 0.30f * Holds) * (1.0f - 0.65f * Down) * (1.0f - 0.35f * Worn);
		Dusty = Clamp01(Dusty * (0.65f + 0.7f * Broad)) * (1.0f - 0.55f * Glass);
		C = Mix3(C, Dry, 0.72f * Dusty);
		Rough = Mix1(Rough, 0.97f, Dusty);
		Metal = Metal * (1.0f - Dusty);

		// Mud: thrown up by her tracks, thick on the running gear, thinning to splashes as high as hers reaches, damp and
		// dark in its thick parts, dried pale at its edges.
		float High = max(Mine.x * (0.70f + 0.6f * Broad), 0.05f);
		float Reach = Clamp01(1.0f - Height / High);
		float Part = Mine.y * (1.15f * sqrt(Reach) * (0.35f + 0.65f * Reach) + 0.35f * Holds * Soft(0.0f, 0.25f, Reach)
			+ 0.045f * Clamp01(1.8f - Height / High));
		Part = Part * (1.0f - 0.45f * Top * Clamp01(Height * 1.5f - 0.6f)) * (1.0f - 0.45f * Worn * (1.0f - Track)) * (1.0f - 0.8f * Glass) * (1.0f - 0.35f * Track);
		// (a thin film of it first, brushed and splashed over all that lies as low, so no clean paint shows between the cakes)
		float Film = Clamp01(Mine.y * 1.2f) * Soft(0.0f, 0.55f, Reach) * (0.80f + 0.20f * Soft(0.15f, 0.6f, Mud.z)) * (1.0f - 0.8f * Glass) * (1.0f - 0.5f * Track);
		C = Mix3(C, Mix3(Dry, Soil, 0.6f) * 0.70f, 0.80f * Film);
		Rough = Mix1(Rough, 0.95f, Film);
		Metal = Metal * (1.0f - 0.8f * Film);
		float Lands = Mud.z * 0.80f + Steel.z * 0.20f;
		float Caked = Share(Lands, Clamp01(Part), 0.16f);
		float Thick = Caked * Soft(0.0f, 0.5f, Lands - (1.0f - Clamp01(Part)));
		float3 Damp = Soil * 0.42f;
		float3 Clay = Mix3(Mix3(Dry, Soil, 0.55f), Damp, Clamp01(0.25f + 0.9f * Thick) * (0.55f + 0.45f * Steel.w));
		C = Mix3(C, Clay * (0.82f + 0.36f * Mud.w), 0.94f * Caked);
		Rough = Mix1(Rough, 0.95f - 0.12f * Thick, Caked);
		Metal = Metal * (1.0f - Caked);
		Slope = Slope * (1.0f - 0.8f * Caked) + MudSlope * (0.42f * Caked);

		// The dark of her own corners (the sheet's; the engine adds none of it).
		// (and her roofs and decks lifted for an eye high over the field, in her own colours: worn dark on worn dark ground,
		// she was lost from the general's height. Not on sand or snow, where the dark is what she is found by.)
		float Found = Clamp01(Away) * Top * (1.0f - Glass) * (1.0f - Clamp01(Snow)) * (1.0f - Soft(0.12f, 0.24f, Soil.x * 0.3f + Soil.y * 0.55f + Soil.z * 0.15f));
		C = C * Mix1(0.40f + 0.25f * Found, 1.0f, sqrt(Clamp01(Open * 1.25f))) * (1.0f + 0.80f * Found);

		// The weather.
		float Wet = Clamp01(Rain) * (0.45f + 0.55f * Clamp01(Open));
		C = C * (1.0f - 0.34f * Wet);
		Rough = Mix1(Rough, 0.40f, 0.62f * Wet * (1.0f - 0.4f * Caked));
		// Snow that has fallen on her: on what lies flat, for it slides off her slopes and she shakes it down as she drives;
		// trodden and blown off in patches, a dusting toward their edges, and the thinner for an eye high over the field, as
		// her whitewash is. (One smooth sheet, it covered a T-34's whole sloping hull and none of her turret: two tanks in one.)
		float Holding = Soft(0.60f, 0.98f, Up) * (1.12f - 0.30f * Worn - 0.18f * Clamp01(Away));
		float Lies = Clamp01(Snow) * Soft(0.35f, 0.7f, Open) * Soft(-0.13f, 0.17f, Holding - (0.58f * Broad + 0.42f * Steel.w));
		C = Mix3(C, float3(0.72f, 0.76f, 0.82f), 0.85f * Lies);
		Rough = Mix1(Rough, 0.8f, Lies);
		Slope = Slope * (1.0f - 0.8f * Lies);

		// Burnt out: what the fire left is the mesh's own colour; only its tooth, its corners and the mud stay.
		float3 Charred = Painted * (0.70f + 0.6f * Uneven) * Mix1(0.40f, 1.0f, sqrt(Clamp01(Open * 1.25f)));
		Charred = Mix3(Charred, Clay * 0.7f, 0.55f * Caked);
		C = Mix3(C, Charred, Clamp01(Burnt));
		Rough = Mix1(Rough, 0.95f, Clamp01(Burnt));
		Metal = Metal * (1.0f - Clamp01(Burnt));

		Out.Colour = float3(max(C.x, 0.004f), max(C.y, 0.004f), max(C.z, 0.004f));
		Out.Slope = Slope;
		Out.Rough = clamp(Rough, 0.2f, 1.0f);
		Out.Metal = Clamp01(Metal);
		Out.Shine = Shine;
		Out.Shade = Clamp01(0.15f + 0.95f * Open);
		return Out;
	}
};
