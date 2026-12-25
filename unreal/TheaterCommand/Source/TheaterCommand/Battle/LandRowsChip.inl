// How a field lies, seen from the general's height and from a man's (release 2, the row "fieldrows"; LandField's
// Ground::MapFields): its corn's drill rows, its swaths, its furrows, the ragged grass along its edge, and a lane's two
// wheel tracks with the grass between them. The tiles' points are four metres apart and can hold none of it.
//
// ONE TEXT, TWO COMPILERS, as Battle/LandArmourSkin.inl: read as it stands by Tools/build_content.py into M_LandFields'
// Custom node (HLSL), and included by the cloud's painter (Tools/land_field/land_surface_picture.h, C++), so the pictures
// made without the engine are made by the very text the game runs. So: floats written with an f, no swizzles but .x .y .z
// .w, no vector ?:, no references, no out parameters, no preprocessor lines, every helper before its use.
//
// What it is given: the fields' map read at its nearest point (Near) and between its four points round (Said), each byte
// 0 to 1 as a picture is read, in LandField::Ground::FieldMap's own order; and T_LandRows (Tools/land_look), 24 m across
// the rows by 64 m along them: x corn standing in its drill rows, y stubble or mown hay in the cutter's swaths, z ploughed
// land in its furrows, w plants in rows a stride apart. 0.5 is "as painted".

struct FLandRows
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

	// Which way the parcel's rows run, radians from east round to north.
	float Way(float4 Near)
	{
		return Near.x * 255.0f / 256.0f * 3.14159265f;
	}

	// What lies there (LandField::Lies, 0 to 4), and the lane's half width in metres (0 off the lanes).
	float Kind(float4 Near)
	{
		return floor(floor(Near.y * 255.0f + 0.5f) / 32.0f);
	}

	float LaneHalf(float4 Near)
	{
		float Whole = floor(Near.y * 255.0f + 0.5f);
		return (Whole - floor(Whole / 32.0f) * 32.0f) / 5.0f;
	}

	// A place (or a step) on the ground, metres east and north, on T_LandRows: x across the rows, y along them.
	float2 Turned(float Angle, float East, float North)
	{
		float C = cos(Angle);
		float S = sin(Angle);
		return float2((North * C - East * S) / 24.0f, (East * C + North * S) / 64.0f);
	}

	// The four points of the map round a place, by how far it is between them.
	float4 Between(float4 A, float4 B, float4 C, float4 D, float X, float Y)
	{
		float4 Low = A * (1.0f - X) + B * X;
		float4 High = C * (1.0f - X) + D * X;
		return Low * (1.0f - Y) + High * Y;
	}

	// A number of its own for a pass of the drill or the mower, -1 to 1: the Nth of a field whose rows run so.
	float Draw(float N, float Angle)
	{
		float V = sin(N * 12.9898f + Angle * 37.719f) * 43.5453f;
		return (V - floor(V)) * 2.0f - 1.0f;
	}

	// How one pass stands against the next, Across metres over the rows: each a little lighter or darker from one end of
	// the field to the other, and four of them together (a day's work, a seed lot) the same, broader. 1 is as painted. Both
	// are let go where a pixel spans as much (Pixel, metres over the rows), or the far fields would crawl.
	float Strip(float Across, float Wide, float Angle, float Pixel)
	{
		float N = floor(Across / Wide);
		float Lot = floor(N / 4.0f);
		return 1.0f + 0.055f * Draw(N, Angle) * Clamp01(1.5f - Pixel / Wide) + 0.05f * Draw(Lot + 71.0f, Angle) * Clamp01(1.5f - 0.25f * Pixel / Wide);
	}

	// The drill and the mower first go round a field, two or three times, and then up and down it: within 8 m of its edge
	// the rows follow the edge. What stands there, 0.5 as painted: the passes' seams, Edge metres in.
	float Rounds(float Edge, float Wide, float Pixel)
	{
		float P = Edge / Wide;
		float F = abs(P - floor(P + 0.5f)) * Wide;
		return 0.5f + (0.02f - 0.13f * Clamp01(1.0f - F / 0.4f)) * Clamp01(1.5f - Pixel / Wide);
	}

	// Whether a meadow's rank grass is drawn here: past where it stands as clumps (LandGrass, 34 to 62 m round the eye),
	// where grass grows and nothing lies in rows. Near.x says how much (FieldMap): then T_LandSward is read, not T_LandRows.
	float Grown(float4 Near)
	{
		return Near.y * 255.0f < 0.5f && Near.x * 255.0f > 15.5f ? 1.0f : 0.0f;
	}

	// The rank grass from above, blade by blade (T_LandSward, 32 m square: x the steppe's feather grass, y a hay meadow, z a
	// grazed pasture's clumps, w how much of what is seen is pale tops). What the ground's colour is multiplied by. Deep:
	// metres from the eye; Slant: how many times longer than wide a pixel lies on the ground, so how flat one looks over it:
	// from low down only the tops are seen, one behind the other, never the ground between.
	float3 Sward(float4 Near, float4 Read, float Lie, float Up, float Worn, float Rows, float Deep, float Slant)
	{
		float Whole = floor(Near.x * 255.0f + 0.5f);
		float Cover = floor(Whole / 16.0f) / 15.0f;
		float Awns = Whole / 15.0f - 16.0f * Cover;
		float Steppe = Clamp01((Awns - 0.55f) / 0.2f);
		float Hay = Clamp01((Cover - 0.45f) / 0.2f) * (1.0f - Steppe);
		float Grazed = Clamp01(Cover / 0.35f) * (1.0f - Steppe) * (1.0f - Hay);
		float Shown = Clamp01((Deep - 30.0f) / 32.0f) * Up * (1.0f - 0.8f * Worn);
		float Blades = ((Read.x - 0.5f) * Steppe + (Read.y - 0.5f) * Hay + (Read.z - 0.5f) * Grazed) * 2.0f * Rows * (0.65f + 0.7f * Lie);
		float Tops = Read.w * (Steppe + 0.5f * Hay) * Awns;
		float Low = Clamp01((Slant - 4.0f) / 16.0f) * Cover * Awns;
		float Lit = 1.0f + Shown * (Blades + 0.16f * Low);
		return float3(Lit * (1.0f + Shown * (0.16f * Tops + 0.10f * Low)), Lit * (1.0f + Shown * (0.07f * Tops + 0.04f * Low)), Lit * (1.0f - Shown * (0.10f * Tops + 0.10f * Low)));
	}

	// What the ground's colour is multiplied by. Read: T_LandRows there, or T_LandSward where
	// Grown says so. PatchA, PatchB: the field's lie (T_LandLie's own
	// value at its two sizes), which frays the edges and lets the rows show here more and there less. Up: 1 where the
	// ground faces up. How strong the rows are, the grass at the field's edge and the lane's tracks; and how green a lane's
	// verge grows (FieldMap::LaneGreen). Across: metres over the rows (Turned's x by its 24), and how many of them a pixel
	// spans. Longest: the metres of ground a pixel spans the way it spans the most, Slant how many times the other way.
	// Deep: metres from the eye; Worn: 1 where the sward is trodden to the earth.
	float3 Tint(float4 Near, float4 Said, float4 Read, float PatchA, float PatchB, float Up, float Rows, float Headland, float Lanes, float Green, float Across, float Pixel, float Longest, float Slant, float Deep, float Worn)
	{
		float K = Kind(Near);
		float R = K < 1.5f ? Read.x : (K < 2.5f ? Read.y : (K < 3.5f ? Read.z : Read.w));
		float On = K > 0.5f && K < 4.5f ? 1.0f : 0.0f;
		// (corn and hay: each pass its own tone, and the first rounds along the field's edge; the patches of the lie fade
		// the rows on a stubble or a ploughed field, and hardly on standing corn, whose lines run on unbroken)
		float Corn = K > 0.5f && K < 1.5f ? 1.0f : 0.0f;
		float Hay = K > 1.5f && K < 2.5f ? 1.0f : 0.0f;
		float Breadth = Mix1(2.6667f, 1.6f, Hay);
		float Rim = Said.w * 255.0f / 16.0f;
		float In = Clamp01((Rim - 3.0f * Breadth) / 0.5f);
		float Drilled = Corn + Hay;
		float Passes = Mix1(Strip(Rim + 400.0f * Breadth, Breadth, Way(Near), Pixel), Strip(Across, Breadth, Way(Near), Pixel), In);
		R = Mix1(R, Mix1(Rounds(Rim, Breadth, Pixel) + 0.3f * (R - 0.5f) + 0.35f * (PatchA - 0.5f), R, In), Drilled);
		float Row = 1.0f + (R - 0.5f) * 2.0f * Rows * Mix1(0.5f + PatchB, 1.0f, 0.7f * Corn) * Up * On;
		Row = Row * Mix1(1.0f, Passes, Drilled * Up * Rows);
		// (the plough and the drill turn short of the edge: a metre or so of rank grass and weeds, frayed)
		float Edge = Said.w * 255.0f / 16.0f + (PatchA - 0.5f) * 1.6f;
		float Rough = Clamp01((1.5f - Edge) / 1.1f) * Headland * On;
		float3 Out = float3(Mix1(Row, 0.62f, Rough), Mix1(Row, 0.80f, Rough), Mix1(Row, 0.55f, Rough));

		if (Grown(Near) > 0.5f)
		{
			float3 Grass = Sward(Near, Read, PatchB, Up, Worn, Rows, Deep, Slant);
			Out = float3(Out.x * Grass.x, Out.y * Grass.y, Out.z * Grass.z);
		}

		// A lane's floor: two wheel tracks, bare and pale; the strip between them grassed on a narrow lane; a second pair
		// of tracks where two carts can pass; and the verge's rank grass, a ragged line at its side.
		float Half = LaneHalf(Near);
		if (Half > 0.1f)
		{
			float D = abs(Said.z * 255.0f - 128.0f) / 16.0f + (PatchA - 0.5f) * 0.5f;
			float Wide = Half > 2.9f ? 1.0f : 0.0f;
			float Off = abs(D - Half * 0.48f * Wide);
			float Track = Clamp01(1.0f - abs(Off - 0.78f) / 0.42f) * (0.55f + 0.9f * PatchB) * Lanes;
			float Crown = Clamp01(1.4f - Off / 0.32f) * Mix1(1.0f, 0.45f, Wide) * 0.8f * Clamp01(PatchB * 2.2f - 0.35f);
			float Verge = Clamp01((D - Half + 0.5f) / 0.35f) * Clamp01((Half + 1.6f - D) / 0.8f);
			float Rank = max(Verge, Crown) * Lanes;
			// (far off the verge is a faint darker line beside the dust, not two green ones)
			Green = Green * Clamp01(1.6f - 0.5f * Longest);
			Rank = Rank * Mix1(1.0f, 0.55f, Clamp01(0.5f * Longest - 0.6f));
			float Pale = 1.0f + 0.32f * Track;
			Out = float3(Out.x * Pale * Mix1(1.0f, Mix1(0.86f, 0.55f, Green), Rank), Out.y * Pale * Mix1(1.0f, Mix1(0.85f, 0.74f, Green), Rank), Out.z * Pale * Mix1(1.0f, Mix1(0.83f, 0.42f, Green), Rank));
		}
		return Out;
	}
};
