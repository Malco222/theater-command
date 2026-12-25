// How a field lies, seen from the general's height and from a man's (release 2, the row "fieldrows"; LandField's
// Ground::MapFields): its corn's drill rows, its swaths, its furrows, the ragged grass along its edge, and a lane's two
// wheel tracks with the grass between them. The tiles' points are four metres apart and can hold none of it, nor the fields'
// own tones, nor what lies over the land (snow, sand, grass, scrub): Laid.
//
// ONE TEXT, TWO COMPILERS, as Battle/LandArmourSkin.inl: read as it stands by Tools/build_content.py into M_LandFields'
// two Custom nodes (HLSL; Laid in the first, Tint in the second), and included by the cloud's painter (Tools/land_field/land_surface_picture.h, C++), so the pictures
// made without the engine are made by the very text the game runs. So: floats written with an f, no swizzles but .x .y .z
// .w, no vector ?:, no references, no out parameters, no preprocessor lines, every helper before its use, and no helper's
// answer handed straight to Clamp01 (the cloud's shader compiler, glslang, loses its way there; the check says so).
//
// What it is given: the fields' map read at its nearest point (Near) and between its four points round (Said), each byte
// 0 to 1 as a picture is read, in LandField::Ground::FieldMap's own order; and T_LandRows (Tools/land_look), 24 m across
// the rows by 64 m along them: x corn standing in its drill rows, y stubble or mown hay in the cutter's swaths, z ploughed
// land in its furrows, w plants in rows a stride apart. 0.5 is "as painted".

// What the ground is at a place, before its grain: Paint its colour, as a mesh keeps its colours (not yet linear); Lean how
// its small shapes tip its facing (east, north); Cover how much of it is hidden by what lies over the land, 0 to 1; Even how
// much of it is a worked field, which stands more even than a meadow (over 1: no patches at all).
struct FLandLaid
{
	float3 Paint;
	float2 Lean;
	float Cover;
	float Even;
};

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

	// The ground's own colour, as a mesh keeps its colours (not yet linear): Mesh is what the tile's points say, its w 1 where
	// that is the colour itself and 0 where it is what the place's differs from its field's plain tone (0.502 as painted:
	// Ground::Unpaint); Paint is the field's tone there (FieldMap::Paint), read between its points.
	float3 Painted(float4 Mesh, float4 Paint)
	{
		float Of = (1.0f - Mesh.w) * 1.9921875f;
		return float3(Mesh.x * (Mesh.w + Of * Paint.x), Mesh.y * (Mesh.w + Of * Paint.y), Mesh.z * (Mesh.w + Of * Paint.z));
	}

	// How much of one ground shows through another, crisp by the metre: Share how much of it does there on the whole (0 to 1),
	// Mask how high what hides it lies at this very place (0 to 1, each height as often as the next). Where a pixel spans more
	// than the shapes do (Pixel, metres; Shape, theirs), the share itself.
	float Bared(float Share, float Mask, float Pixel, float Shape)
	{
		float Soft = 0.14f + 0.5f * Clamp01(Pixel / Shape);
		float Crisp = Clamp01((Share * (1.0f + Soft) - Mask) / Soft);
		return Mix1(Crisp, Share, Clamp01(0.8f * Pixel / Shape - 0.6f));
	}

	// A number of its own for a point of a lattice, 0 to 1 (East and North whole, taken round 256, which a float carries).
	float Dice(float East, float North)
	{
		float X = East - 256.0f * floor(East / 256.0f);
		float Y = North - 256.0f * floor(North / 256.0f);
		float V = sin(X * 12.9898f + Y * 78.233f) * 437.585f;
		return V - floor(V);
	}

	// Smooth lumps a metre of the lattice across, 0 to 1.
	float Lump(float East, float North)
	{
		float X = floor(East);
		float Y = floor(North);
		float U = East - X;
		float V = North - Y;
		U = U * U * (3.0f - 2.0f * U);
		V = V * V * (3.0f - 2.0f * V);
		float Low = Mix1(Dice(X, Y), Dice(X + 1.0f, Y), U);
		float High = Mix1(Dice(X, Y + 1.0f), Dice(X + 1.0f, Y + 1.0f), U);
		return Mix1(Low, High, V);
	}

	// How thrown soil lies: clods, crumbs and dust, 0 to 1, each height about as often as the next.
	float Crumbs(float East, float North)
	{
		float V = 0.42f * Lump(East * 1.6f, North * 1.6f) + 0.33f * Lump(North * 4.3f + 17.0f, East * 4.3f) + 0.25f * Lump(East * 11.0f, North * 11.0f + 31.0f);
		return Clamp01(0.5f + 2.1f * (V - 0.5f));
	}

	// A place on the picture of what lies over the land, 64 m a repeat: x along the wind (LandSnow's own, from the
	// west-north-west), y across it.
	float2 Downwind(float East, float North)
	{
		return float2((0.94f * East - 0.34f * North) / 64.0f, (0.34f * East + 0.94f * North) / 64.0f);
	}

	// The ground itself. Mesh and Tone: Painted's, Tone's w how much of the second ground shows there (FieldMap::Paint).
	// Natural: 1 on the open land, 0 on what men made of it (a lane, a yard, a crater). Read: what lies in rows there, 0.5 as
	// painted. Over and Wide: the picture of what lies over the land (T_LandDrift and its like), and the same read wider: x, y
	// how steeply it rises along the wind and across it (0.5 level, 0 and 1 half as steep as a roof of 45 degrees), z how high
	// it lies, w its own light and dark. Under: the second ground's colour, w 0 where that is the field's own tone (snow). How:
	// x what lies over the land (LandField::LiesOver: 0 nothing, 1 snow, 2 the desert's sand, 3 scrub, 4 the steppe's grass, 5 grass as high as a man, 6 a meadow's tussocks), y how
	// strongly its shapes lean the light, z how many metres across they are. In: 1 inside the fields' map, falling to 0 at
	// its rim. Pixel: the metres of ground a pixel spans. Lit: what the ground's
	// colour under a shell's hole is over its field's tone (green, red; 0.502 as painted: LandField's ThinPaint), 0 on what is
	// no hole: there soil and ground meet by the clod (Crumbs), as earth thrown over grass or snow does, and never as one smear
	// of both. Place: metres east and north.
	FLandLaid Laid(float4 Mesh, float Natural, float4 Near, float4 Read, float4 Tone, float4 Over, float4 Wide, float4 Under, float4 How, float In, float Pixel, float2 Lit, float2 Place)
	{
		FLandLaid Out;
		float K = Kind(Near);
		float On = K > 0.5f && K < 4.5f ? 1.0f : 0.0f;
		Out.Paint = How.x > 0.5f && How.x < 1.5f ? float3(Mesh.x, Mesh.y, Mesh.z) : Painted(Mesh, Tone);
		float Thrown = 1.0f - Natural;
		if (Lit.x > 0.01f && Thrown > 0.004f && Thrown < 0.996f)
		{
			// (the ground's own colour, and what is left of the mesh's without it is the soil's: paler where little lies)
			float White = How.x > 0.5f && How.x < 1.5f ? 1.0f : 0.0f;
			float3 Bed = float3(Mix1(Tone.x, Under.x, White), Mix1(Tone.y, Under.y, White), Mix1(Tone.z, Under.z, White));
			Bed = float3(Bed.x * Lit.y * 1.9921875f, Bed.y * Lit.x * 1.9921875f, Bed.z * (Lit.x + Lit.y) * 0.99609375f);
			float Crumb = Crumbs(Place.x, Place.y);
			float Most = Mix1(1.1f - 0.25f * Crumb, 1.0f, Clamp01(4.0f * Thrown - 3.0f));
			float Least = max(Thrown, 0.45f);
			float3 Earth = float3(Clamp01(Bed.x + (Out.Paint.x - Bed.x) / Least) * Most, Clamp01(Bed.y + (Out.Paint.y - Bed.y) / Least) * Most, Clamp01(Bed.z + (Out.Paint.z - Bed.z) / Least) * Most);
			// (no soil is blue: what is left over grass would be)
			Earth.z = min(Earth.z, max(White, 0.92f * Earth.y));
			float Lies = Bared(Thrown, Crumb, Pixel, 0.5f);
			float Clear = Clamp01(2.5f * Thrown);
			Bed = float3(Mix1(Out.Paint.x, Bed.x, Clear), Mix1(Out.Paint.y, Bed.y, Clear), Mix1(Out.Paint.z, Bed.z, Clear));
			Out.Paint = float3(Mix1(Bed.x, Earth.x, Lies), Mix1(Bed.y, Earth.y, Lies), Mix1(Bed.z, Earth.z, Lies));
			Natural = 1.0f - Lies;
		}
		Out.Lean = float2(0.0f, 0.0f);
		Out.Cover = 0.0f;
		Out.Even = On * Natural;
		if (How.x > 0.5f)
		{
			float Here = Natural * In;
			float Share = Tone.w * Here;
			// (snow, sand and the steppe's grass lie as the wind drew them, bushes do not; sand and that grass have low
			// thorn bushes between)
			float Tussocks = How.x > 5.5f ? 1.0f : 0.0f;
			float Drifts = How.x < 2.5f || How.x > 3.5f ? 1.0f - Tussocks : 0.0f;
			float Turf = How.x > 3.5f ? 1.0f - Tussocks : 0.0f;
			float Thorny = How.x > 1.5f ? Drifts : 0.0f;
			float Lying = Mix1(Over.z, 1.0f - Over.z, Tussocks);
			Lying = Mix1(Lying, 0.5f + 1.35f * (0.55f * Over.z + 0.45f * Wide.z - 0.5f), Drifts);
			float High = Clamp01(Lying);
			// (the crests of a ploughed field and the rows of a stubble stand out of thin snow first)
			float Row = K < 1.5f ? Read.x : (K < 2.5f ? Read.y : (K < 3.5f ? Read.z : Read.w));
			float Rows = (How.x < 1.5f ? 0.6f : 0.0f) * On * Clamp01(1.4f - Pixel / 0.5f);
			float Mask = Mix1(High, Clamp01(0.5f - 1.5f * (Row - 0.5f)), Rows);
			float Shown = Bared(Share, Mask, Pixel, How.z);
			// (close by, high grass and bushes stand there themselves, and their picture, lying flat, would be a mat of them:
			// all but gone)
			float Growth = How.x > 2.5f && How.x < 3.5f ? 1.0f : 0.0f;
			float Off = Clamp01((Pixel - 0.02f) / 0.07f);
			Shown = Shown * Mix1(1.0f, 0.06f + 0.94f * Off, How.x > 4.5f ? 1.0f : Growth);
			float Lies = Here * (Drifts > 0.5f ? 1.0f - Shown : Shown);
			// (the wind works one place hard and leaves the next smooth, as the wider reading of its picture lies)
			float Worked = How.y * Lies * Mix1(1.0f, 0.35f + 1.1f * Wide.z, Drifts);
			float Up = ((Over.x - 0.5f) + 0.8f * Drifts * (Wide.x - 0.5f)) * Worked;
			float Side = ((Over.y - 0.5f) + 0.8f * Drifts * (Wide.y - 0.5f)) * Worked;
			Out.Lean = float2(-(0.94f * Up + 0.34f * Side), -(-0.34f * Up + 0.94f * Side));
			// (fresh snow or sand is lightest where it lies highest; the hollows are older and greyer)
			float Scrub = 1.0f - Drifts;
			float Own = 1.0f + Here * ((Clamp01(1.0f - 9.0f * Scrub * (Over.w - 0.85f)) * (Over.w - 0.5f)) * How.w * Mix1(1.0f, 0.1f + 0.9f * Shown, Scrub) + 0.07f * Drifts * (High - 0.5f) * (1.0f - Shown));
			// (snow's is the field's own tone, the tussocks' the meadow's own colour turned)
			float3 Second = Under.w > 0.5f ? float3(Under.x, Under.y, Under.z) : float3(Tone.x, Tone.y, Tone.z);
			Second = float3(Second.x * Mix1(1.0f, Out.Paint.x, Tussocks), Second.y * Mix1(1.0f, Out.Paint.y, Tussocks), Second.z * Mix1(1.0f, Out.Paint.z, Tussocks));
			// (the desert's thorn bushes, the darkest of its picture, 0.04 to 0.24 by which of them come first where few grow:
			// LandScape::BushAt. Grey-green, neither ground's)
			float Bush = Thorny > 0.5f ? Here * Clamp01((0.34f - Over.w) / 0.08f) * Clamp01(6.0f * (1.05f - 5.0f * (Over.w - 0.04f) - Share)) : 0.0f;
			Out.Paint = float3(Mix1(Out.Paint.x, Second.x, Shown) * Own, Mix1(Out.Paint.y, Second.y, Shown) * Own, Mix1(Out.Paint.z, Second.z, Shown) * Own);
			Out.Paint = float3(Mix1(Out.Paint.x, 0.30f, Bush), Mix1(Out.Paint.y, 0.285f, Bush), Mix1(Out.Paint.z, 0.19f, Bush));
			// (grass keeps the ground's own grain, sand and scrub smooth it)
			Out.Cover = Mix1(Lies * (1.0f - 0.65f * max(Turf, Tussocks)), 1.0f, Bush);
			// (pale stones lie on the ground between the scrub, the lightest of its picture, where the land has them: Under.w
			// over 1 says how many)
			float Stone = Scrub * Here * Mix1(1.0f, Off, Growth) * (1.0f - Shown) * Clamp01(Under.w - 1.0f) * Clamp01((Over.w - 0.86f) / 0.05f) * Clamp01(Tone.w / 0.14f);
			Out.Paint = float3(Mix1(Out.Paint.x, 0.55f, Stone), Mix1(Out.Paint.y, 0.515f, Stone), Mix1(Out.Paint.z, 0.435f, Stone));
			// (dry land has no patches but the wind's)
			if (Thorny > 0.5f) Out.Even = Mix1(Out.Even, 1.5f - 0.3f * Turf, Here);
			Out.Even = max(Out.Even, Tussocks * Here * Clamp01(12.0f * Tone.w));
		}
		return Out;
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
	// Deep: metres from the eye; Worn: 1 where the sward is trodden to the earth; Fine: how light the ground's own grain is
	// there (T_LandGrain, 0.5 "as painted").
	float3 Tint(float4 Near, float4 Said, float4 Read, float PatchA, float PatchB, float Up, float Rows, float Headland, float Lanes, float Green, float Across, float Pixel, float Longest, float Slant, float Deep, float Worn, float Fine)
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
		// (a point of the picture is as broad as a hand: at a man's feet its furrows would be a blur of dark bars. The ground's
		// own grain breaks them there into lumps, light where one stands and dark between, and they are fainter: the clods,
		// the stubble and the stalks stand there themselves)
		float Close = Clamp01(1.4f - Longest / max(0.03f * Slant, 0.0001f));
		float Lumps = Clamp01(0.5f + 1.2f * (R - 0.5f) + 2.2f * (Fine - 0.5f));
		R = Mix1(R, 0.5f + 0.75f * (Lumps - 0.5f), Close);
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
