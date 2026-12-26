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

// The ground in the rain (the row "falling", M_LandFieldsWet), after all that is told of it dry: Paint its colour, as light
// (linear); Shine the sky it gives back, the same way; Facing which way it faces (east, north, up); Rough how dull it is to
// the lamps.
struct FLandWet
{
	float3 Paint;
	float3 Shine;
	float3 Facing;
	float Rough;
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

	// What lies there (LandField::Lies, 0 to 7), and the lane's half width in metres (0 off the lanes, and on a street, 5:
	// see Paved).
	float Kind(float4 Near)
	{
		return floor(floor(Near.y * 255.0f + 0.5f) / 32.0f);
	}

	// Whether something lies in rows there (T_LandRows is read then, and only then): not on a meadow or a lane (0), nor on a
	// street (5).
	float Rowed(float4 Near)
	{
		float K = Kind(Near);
		return K > 0.5f && (K < 4.5f || K > 5.5f) ? 1.0f : 0.0f;
	}

	// Whether a meadow's rank grass is drawn here: past where it stands as clumps (LandGrass, 34 to 62 m round the eye),
	// where grass grows and nothing lies in rows. Near.x says how much (FieldMap): then T_LandSward is read, not T_LandRows.
	float Grown(float4 Near)
	{
		return Near.y * 255.0f < 0.5f && Near.x * 255.0f > 15.5f ? 1.0f : 0.0f;
	}

	// How much of that grass stands in pale awns, 0 to 1: over a half it is the steppe's.
	float Awned(float4 Near)
	{
		float Whole = floor(Near.x * 255.0f + 0.5f);
		return (Whole - 16.0f * floor(Whole / 16.0f)) / 15.0f;
	}

	float LaneHalf(float4 Near)
	{
		float Whole = floor(Near.y * 255.0f + 0.5f);
		float Fifths = Whole - floor(Whole / 32.0f) * 32.0f;
		return Fifths > 30.5f || (Whole > 159.5f && Whole < 191.5f) ? 0.0f : Fifths / 5.0f;
	}

	// Whether it is a garden's bed (LandField::BedMark): dug to its edge and with a trodden path round it, where a field ends in
	// a strip of rank grass.
	float Bedded(float4 Near)
	{
		float Whole = floor(Near.y * 255.0f + 0.5f);
		return Whole - floor(Whole / 32.0f) * 32.0f > 30.5f && (Whole < 159.5f || Whole > 191.5f) ? 1.0f : 0.0f;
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

	// Bared, below, its edge as soft as one likes: Least, how far the heights go on either side of it (0.14 there).
	float Torn(float Share, float Mask, float Pixel, float Shape, float Least)
	{
		float Soft = Least + 0.5f * Clamp01(Pixel / Shape);
		float Crisp = Clamp01((Share * (1.0f + Soft) - Mask) / Soft);
		return Mix1(Crisp, Share, Clamp01(0.8f * Pixel / Shape - 0.6f));
	}

	// How much of one ground shows through another, crisp by the metre: Share how much of it does there on the whole (0 to 1),
	// Mask how high what hides it lies at this very place (0 to 1, each height as often as the next). Where a pixel spans more
	// than the shapes do (Pixel, metres; Shape, theirs), the share itself.
	float Bared(float Share, float Mask, float Pixel, float Shape)
	{
		return Torn(Share, Mask, Pixel, Shape, 0.14f);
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

	// A clod of thrown soil, one to a cell of a lattice where Share says so (0 to 1): six broken sides, no two clods alike, flat
	// on top, its flanks leaning out, the ground dark round its foot. x, y how it leans the ground, east and north; z what the
	// ground's colour is multiplied by.
	float3 Clod(float2 Place, float Cell, float Salt, float Share, float Pixel)
	{
		float X = floor(Place.x / Cell);
		float Y = floor(Place.y / Cell);
		float3 Out = float3(0.0f, 0.0f, 1.0f);
		// (its fade has put it out from 2.43 times its own size a pixel, and the largest is 0.41 of a cell across: past that nothing is
		// asked of it)
		if (Pixel < Cell)
		{
			if (Dice(X + Salt, Y) < Share)
			{
				float A = Dice(X, Y + Salt + 11.0f);
				float Size = Cell * (0.14f + 0.27f * A * A);
				if (Pixel < 2.43f * Size)
				{
					float B = Dice(X + 31.0f, Y + Salt);
					float C = Dice(X + 7.0f, Y + Salt + 3.0f);
					float East = Place.x - (X + 0.5f + (0.86f - 2.0f * Size / Cell) * (B - 0.5f)) * Cell;
					float North = Place.y - (Y + 0.5f + (0.86f - 2.0f * Size / Cell) * (C - 0.5f)) * Cell;
					float Cs = cos(3.14159265f * B);
					float Sn = sin(3.14159265f * B);
					float U = East * Cs + North * Sn;
					float V = North * Cs - East * Sn;
					float W1 = 0.5f * U + 0.87f * V;
					float W2 = 0.5f * U - 0.87f * V;
					float Off = max(max((0.8f + 0.5f * C) * U, (C - 1.35f) * U), max(max((0.8f + 0.6f * A) * W1, (B - 1.5f) * W1), max((0.75f + 0.6f * B) * W2, (0.7f * C - 1.4f) * W2))) / Size;
					float Fade = Clamp01(1.7f - 0.7f * Pixel / Size);
					float On = Clamp01((1.0f - Off) * Size / Pixel + 0.5f) * Fade;
					float Flank = On * Clamp01((Off - 0.2f) / 0.6f) * 0.95f / Size;
					float Foot = 1.0f - 0.24f * Fade * Clamp01(1.0f - (Off - 0.9f) / 0.8f);
					Out = float3(East * Flank, North * Flank, Mix1(Foot, 0.86f + 0.24f * Dice(X + 3.0f, Y + Salt + 19.0f), On));
				}
			}
		}
		return Out;
	}

	// Bits of brick, lime and slate lying about, one to a cell of a lattice where Share says so (0 to 1): a broken outline each,
	// tipped its own way, dark along its foot. Light: how light the ground under them is.
	FLandLaid Grit(FLandLaid Was, float Share, float2 Place, float Cell, float Salt, float Light, float Pixel)
	{
		FLandLaid Out = Was;
		float X = floor(Place.x / Cell);
		float Y = floor(Place.y / Cell);
		// (as a clod's: put out from 2.43 times its own size a pixel, and the largest is 0.31 of a cell)
		if (Pixel < 0.76f * Cell)
		{
			float Few = Dice(X + Salt, Y);
			if (Few < Share)
			{
				float A = Dice(X, Y + Salt + 11.0f);
				float Size = Cell * (0.10f + 0.21f * A * A);
				if (Pixel < 2.43f * Size)
				{
					float B = Dice(X + 31.0f, Y + Salt);
					float What = Dice(X + 7.0f, Y + Salt + 3.0f);
					float East = Place.x - (X + 0.5f + 0.4f * (A - 0.5f)) * Cell;
					float North = Place.y - (Y + 0.5f + 0.4f * (B - 0.5f)) * Cell;
					float C = cos(6.2831853f * B);
					float S = sin(6.2831853f * B);
					float U = East * C + North * S;
					float V = North * C - East * S;
					// (four broken edges, no two as far from its middle)
					float Ends = min((0.55f + 0.45f * What) * Size - U, (0.45f + 0.5f * A) * Size + 0.94f * U + 0.34f * V);
					float Sides = min((0.35f + 0.45f * B) * Size - 0.42f * U - 0.91f * V, (0.40f + 0.35f * What) * Size + V);
					float In = min(Ends, Sides);
					float Fade = Clamp01(1.7f - 0.7f * Pixel / Size);
					float On = Clamp01(In / Pixel + 0.5f) * Fade;
					float Foot = 1.0f - 0.42f * Clamp01(1.0f + In / (0.45f * Size)) * Clamp01(0.5f + (0.6f * East - 0.8f * North) / Size) * Fade;
					float Tone = (0.42f + 1.35f * Light) * (0.72f + 0.5f * Dice(X + 3.0f, Y + Salt + 19.0f));
					float3 Bit = What < 0.4f ? float3(0.375f, 0.250f, 0.195f) : float3(0.470f, 0.435f, 0.370f);
					if (What > 0.7f) Bit = float3(0.285f, 0.275f, 0.262f);
					On = On * 0.85f;
					Out.Paint = float3(Mix1(Was.Paint.x * Foot, Bit.x * Tone, On), Mix1(Was.Paint.y * Foot, Bit.y * Tone, On), Mix1(Was.Paint.z * Foot, Bit.z * Tone, On));
					Out.Lean = float2(Mix1(Was.Lean.x, 0.9f * (A - 0.5f), On), Mix1(Was.Lean.y, 0.9f * (B - 0.5f), On));
				}
			}
		}
		return Out;
	}

	// A city's street (LandField::Lies::Paved; the row "wallwork"): the roadway in setts, laid in rows from kerb to kerb, each
	// sett a tone of its own and round on top, here and there one gone; a kerb of long stones; and beside it a pavement of
	// flags; behind that a yard's trodden earth and ash. Dust and brick grit lie over it all in drifts, thick in the gutters
	// and where the houses came down, and fill the joints first. Was: the ground as painted there. Near.x: the way the rows run; Near.y over 160: how dusty (0 to 31).
	// Rim: metres in from the kerb, less than nothing outside it. Bare: how much of it no torn earth hides. Steps: how the place moves over a pixel
	// (east and north, over the picture's one side and its other).
	FLandLaid Paved(FLandLaid Was, float4 Near, float Rim, float Bare, float2 Place, float4 Steps, float Pixel)
	{
		FLandLaid Out = Was;
		float Light = 0.30f * Was.Paint.x + 0.59f * Was.Paint.y + 0.11f * Was.Paint.z;
		// (snow hides it: under a whole cover, or whole torn earth, the ground is as it was)
		float Seen = Bare * (1.0f - Clamp01(5.0f * (Light - 0.62f)));
		if (Seen <= 0.0f) return Out;
		float Slow = Lump(Place.x * 0.45f, Place.y * 0.45f) - 0.5f;
		float Broad = Lump(Place.x * 0.13f + 7.0f, Place.y * 0.13f) - 0.5f;
		float Shown = Seen * Clamp01((Rim + 1.6f + 0.6f * Slow) / 0.25f);
		float Dusty = (floor(Near.y * 255.0f + 0.5f) - 160.0f) / 31.0f;
		float Crumb = Crumbs(Place.x, Place.y);
		// (the yards: earth and ash, trodden, crumbs of mortar in it)
		float Yard = Seen - Shown;
		float Trodden = 1.0f + Yard * (0.34f * (Crumb - 0.5f) + 0.13f * Slow + 0.13f * Broad);
		Out.Paint = float3(Was.Paint.x * Trodden, Was.Paint.y * Trodden, Was.Paint.z * Trodden);
		if (Shown > 0.0f)
		{
			float Angle = Way(Near);
			float C = cos(Angle);
			float S = sin(Angle);
			// (along a row, so across the street, and over the rows; and how far a pixel reaches either way)
			float Along = Place.x * C + Place.y * S;
			float Over = Place.y * C - Place.x * S;
			float FootA = max(abs(Steps.x * C + Steps.y * S) + abs(Steps.z * C + Steps.w * S), 0.0015f);
			float FootO = max(abs(Steps.y * C - Steps.x * S) + abs(Steps.w * C - Steps.z * S), 0.0015f);
			float Flag = Rim < 0.0f ? 1.0f : 0.0f;
			float Kerb = Rim < 0.24f ? 1.0f - Flag : 0.0f;
			float Sett = 1.0f - Flag - Kerb;
			float High = 0.135f * Sett + 0.52f * Flag + 0.96f * Kerb;
			float Long = 0.160f * Sett + 0.66f * Flag + 64.0f * Kerb;
			// (laid by hand: the rows wander a little)
			float Rows = (Over + 0.09f * Sett * Slow) / High;
			float RowOf = floor(Rows);
			float InRow = Rows - RowOf;
			float Cols = Along / Long + (0.5f * RowOf + 0.45f * Dice(RowOf, 7.0f)) * (1.0f - Kerb);
			float ColOf = floor(Cols);
			float InCol = Cols - ColOf;
			float Tone = Dice(ColOf, RowOf);
			float Odd = Dice(ColOf + 57.0f, RowOf + 23.0f);
			float Side = min(InCol, 1.0f - InCol) * Long;
			float End = min(InRow, 1.0f - InRow) * High;
			// (its corners rounded, a sett's more than a flag's)
			float Round = 0.010f + (0.012f + 0.014f * Odd) * Sett;
			float Qx = max(Round - Side, 0.0f);
			float Qy = max(Round - End, 0.0f);
			float In = Round - sqrt(Qx * Qx + Qy * Qy);
			float Gap = (0.007f + 0.006f * Odd) * Sett + 0.004f * (Flag + Kerb);
			float Foot = Side < End ? FootA : FootO;
			float Seam = Clamp01((Gap - In) / Foot + 0.5f) * Clamp01(2.0f * Gap / Foot);
			// (seen from so far that a stone is no wider than the pixel, all are one)
			float Told = Clamp01(1.6f - 1.3f * max(FootA / Long, FootO / High));
			float Speak = (0.44f * Sett + 0.26f * Flag + 0.20f * Kerb) * Told;
			float Stone = 1.0f + Speak * (Tone - 0.5f) + 0.22f * Slow + 0.24f * Broad + 0.16f * Flag + 0.24f * Kerb;
			float Hue = 0.09f * (Odd - 0.5f) * Told;
			float3 Laid = float3(Was.Paint.x * Stone * (1.0f + Hue), Was.Paint.y * Stone, Was.Paint.z * Stone * (1.0f - Hue));
			// (earth in the joints and where a sett is gone; the kerb stands a hand over the gutter and shades it)
			float Gone = Sett * Told * (Odd < 0.008f + 0.02f * Dusty ? 1.0f : 0.0f);
			float Shade = Clamp01(1.0f - abs(Rim - 0.255f) / max(0.03f, 0.7f * Pixel)) * Clamp01(0.05f / max(Pixel, 0.0001f));
			float Earth = max(0.9f * Seam, 0.85f * Gone);
			float Under = 1.0f - 0.40f * Shade;
			Laid = float3(Mix1(Laid.x, 0.46f * Was.Paint.x, Earth) * Under, Mix1(Laid.y, 0.43f * Was.Paint.y, Earth) * Under, Mix1(Laid.z, 0.39f * Was.Paint.z, Earth) * Under);
			// What lies over them.
			float Low = Clamp01(1.0f - In / 0.03f);
			float Gutter = Clamp01(1.0f - abs(Rim - 0.5f) / 0.45f);
			float Share = Clamp01(0.04f + 0.42f * Dusty + 1.0f * Slow + 1.1f * Broad + 0.24f * Gutter);
			float Hidden = Bared(Share, Clamp01(Crumb - 0.3f * Low * Told), Pixel, 0.5f);
			float Pale = (0.55f + 1.15f * Light) * (0.82f + 0.36f * Crumb);
			float3 Dust = float3(Mix1(Was.Paint.x, 0.470f, 0.6f) * Pale, Mix1(Was.Paint.y, 0.425f, 0.6f) * Pale, Mix1(Was.Paint.z, 0.355f, 0.6f) * Pale);
			Laid = float3(Mix1(Laid.x, Dust.x, Hidden), Mix1(Laid.y, Dust.y, Hidden), Mix1(Laid.z, Dust.z, Hidden));
			Out.Paint = float3(Mix1(Out.Paint.x, Laid.x, Shown), Mix1(Out.Paint.y, Laid.y, Shown), Mix1(Out.Paint.z, Laid.z, Shown));
			// Round on top, each sitting its own way.
			float Stands = Told * Shown * (1.0f - 0.85f * Hidden) * (1.0f - Gone);
			float Ua = 2.0f * InCol - 1.0f;
			float Uo = 2.0f * InRow - 1.0f;
			float La = (0.50f * Sett * Ua * abs(Ua) + (0.16f * Sett + 0.05f * Flag) * (Tone - 0.5f)) * Stands;
			float Lo = (0.50f * Sett * Uo * abs(Uo) + (0.16f * Sett + 0.05f * Flag) * (Odd - 0.5f)) * Stands;
			Out.Lean = float2(Was.Lean.x + La * C - Lo * S, Was.Lean.y + La * S + Lo * C);
			Out.Cover = max(Was.Cover, Shown * (0.75f - 0.55f * Hidden));
			Out.Even = max(Was.Even, Shown);
		}
		if (Seen > 0.5f && Pixel < 0.12f)
		{
			float Lying = Clamp01(0.03f + 0.5f * Dusty + 0.55f * Broad + 0.35f * Slow) * (1.0f - 0.45f * Clamp01(2.0f * Shown - 1.0f));
			Out = Grit(Out, 1.5f * Lying, Place, 0.075f, 5.0f, Light, Pixel);
			Out = Grit(Out, 0.9f * Lying, Place, 0.19f, 41.0f, Light, Pixel);
		}
		return Out;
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
	// x what lies over the land (LandField::LiesOver: 0 nothing, 1 snow (1.25 in rags and mud: "snowmud"), 2 the desert's sand, 3 scrub, 4 the steppe's grass, 5 grass as high as a man, 6 a meadow's tussocks), y how
	// strongly its shapes lean the light, z how many metres across they are. In: 1 inside the fields' map, falling to 0 at
	// its rim. Pixel: the metres of ground a pixel spans. Lit: what the ground's
	// colour under a shell's hole is over its field's tone (green, red; 0.502 as painted: LandField's ThinPaint), 0 on what is
	// no hole: there soil and ground meet by the clod (Crumbs), as earth thrown over grass or snow does, and never as one smear
	// of both. Place: metres east and north; Steps: how it moves over a pixel (Paved's). Edge: the fields' map's alpha there,
	// between its points: on a street, how far in from its kerb.
	FLandLaid Laid(float4 Mesh, float Natural, float4 Near, float4 Read, float4 Tone, float4 Over, float4 Wide, float4 Under, float4 How, float In, float Pixel, float2 Lit, float2 Place, float4 Steps, float Edge)
	{
		FLandLaid Out;
		float K = Kind(Near);
		float On = Rowed(Near);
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
			// (no soil is blue, nor wine-red: what is left over grass would be)
			Earth.y = max(Earth.y, (1.0f - White) * 0.78f * Earth.x);
			Earth.z = min(Earth.z, max(White, 0.8f * Earth.y));
			float Lies = Bared(Thrown, Crumb, Pixel, 0.5f);
			float Clear = Clamp01(2.5f * Thrown);
			Bed = float3(Mix1(Out.Paint.x, Bed.x, Clear), Mix1(Out.Paint.y, Bed.y, Clear), Mix1(Out.Paint.z, Bed.z, Clear));
			Out.Paint = float3(Mix1(Bed.x, Earth.x, Lies), Mix1(Bed.y, Earth.y, Lies), Mix1(Bed.z, Earth.z, Lies));
			Natural = 1.0f - Lies;
		}
		Out.Lean = float2(0.0f, 0.0f);
		Out.Cover = 0.0f;
		Out.Even = On * Natural;
		float Mud = 0.0f; // (how much of a pixel is mud torn out of the snow)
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
			// (but not on the last steps to the next field: there only the drifts say what is bare, as they do beyond, or a patch
			// that runs on over the edge is cut off by the fields' map's own points, as with a ruler)
			float Snow = How.x < 1.5f ? 1.0f : 0.0f;
			float Fine = Clamp01(1.4f - Pixel / 0.5f);
			float Rags = Snow * Clamp01(8.0f * How.x - 8.5f);
			float Well = Mix1(1.0f, Clamp01((Edge * 15.9375f - 0.9f) / 1.6f), Rags);
			// (from a height a furrow is a line of thinner snow, no edge of its own: rows that cut the snow as sharply there as at a
			// man's feet made a checkerboard of the field)
			float Aloft = Snow * Clamp01((Pixel - 0.014f) / 0.05f);
			float Rows = (0.6f - 0.24f * Aloft) * Snow * On * Fine * Well;
			float Mask = Mix1(High, Clamp01(0.5f - 1.5f * (Row - 0.5f)), Rows);
			float Wet = 1.0f;
			if (Rags * Fine > 0.0f && Share > 0.004f && Share < 0.996f)
			{
				// (a meadow's tufts stand out of it as a plough's crests do, blade by blade: T_LandSward's own, and what shows
				// between them is last year's grass, wet and matted, dark at the blades' feet. And no edge of snow is smooth: it
				// thaws and blows away in crumbs, great and small)
				float Blade = (Awned(Near) > 0.55f ? Read.x : Read.y) - 0.5f;
				float Grass = Grown(Near) * Fine;
				Mask = Mix1(Mask, 1.0f - Clamp01(5.0f * abs(Blade)), 0.5f * Grass * Well);
				Wet = 1.0f + Grass * (1.1f * Blade - 0.12f);
				float Grains = 0.0f;
				if (Pixel < 0.032f) Grains = Lump(Place.x * 31.0f + 5.0f, Place.y * 31.0f) - 0.5f;
				Mask = Clamp01(Mask + 0.36f * Fine * (Crumbs(Place.x, Place.y) - 0.5f) + 0.3f * Clamp01(1.6f - Pixel / 0.02f) * Grains);
			}
			// (at a man's feet that edge is a step in the snow, not a haze: sharpest where a track or a boot tore it down to the mud)
			float Earthen = Rags * Clamp01(12.0f - 12.5f * Tone.y / max(Tone.x, 0.01f));
			float Shown = Torn(Share, Mask, Pixel, How.z, 0.14f - (0.03f * Rags + 0.07f * Earthen) * Clamp01(1.3f - Pixel / 0.03f) + 0.34f * Aloft * (1.0f - Earthen));
			// (and beside it, where nothing tore it, snow ends as a dusting that lets the ground through, thinner and thinner: a
			// field that was either white or black, clod by clod, read as a checkerboard from a height)
			if (Snow > 0.5f && Shown > 0.0f)
			{
				float Dusted = 0.5f * (1.0f - Earthen) * Clamp01(1.0f - (1.45f * Share - Mask) / 0.45f) * Clamp01(1.6f - 0.8f * Pixel / How.z);
				Shown = Shown * (1.0f - Dusted);
			}
			Mud = Earthen * Shown;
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
			// (the places of the desert's bushes, the darkest of its picture, are no shade of the ground's: where none stands
			// they were stains on it)
			float Shade = Mix1(Over.w, 0.5f, Thorny * Clamp01((0.42f - Over.w) / 0.08f));
			float Own = 1.0f + Here * ((Clamp01(1.0f - 9.0f * Scrub * (Over.w - 0.85f)) * (Shade - 0.5f)) * How.w * Mix1(1.0f, 0.1f + 0.9f * Shown, Scrub) + 0.07f * Drifts * (High - 0.5f) * (1.0f - Shown));
			// (snow's is the field's own tone, the tussocks' the meadow's own colour turned)
			float3 Second = Under.w > 0.5f ? float3(Under.x, Under.y, Under.z) : float3(Tone.x, Tone.y, Tone.z);
			Second = float3(Second.x * Mix1(Wet, Out.Paint.x, Tussocks), Second.y * Mix1(Wet, Out.Paint.y, Tussocks), Second.z * Mix1(Wet, Out.Paint.z, Tussocks));
			// (the desert's thorn bushes, the darkest of its picture, 0.04 to 0.24 by which of them come first where few grow:
			// LandScape::BushAt. Grey-green, neither ground's)
			float Bush = Thorny > 0.5f ? Here * Clamp01((0.34f - Over.w) / 0.08f) * Clamp01(6.0f * (1.05f - 5.0f * (Over.w - 0.04f) - Share)) : 0.0f;
			// (close by the bush itself stands there, and its picture is no more than its shade on the ground: whole it was a pool)
			Bush = Bush * (0.2f + 0.8f * Off);
			Out.Paint = float3(Mix1(Out.Paint.x, Second.x, Shown) * Own, Mix1(Out.Paint.y, Second.y, Shown) * Own, Mix1(Out.Paint.z, Second.z, Shown) * Own);
			Out.Paint = float3(Mix1(Out.Paint.x, 0.30f, Bush), Mix1(Out.Paint.y, 0.285f, Bush), Mix1(Out.Paint.z, 0.19f, Bush));
			// (grass keeps the ground's own grain, sand and scrub smooth it)
			// (but close by, sand has grains: its picture's points, a hand apart, would be a blur there)
			float Grains = How.x > 1.5f && How.x < 2.5f ? 0.6f * Clamp01((0.02f - Pixel) / 0.014f) : 0.0f;
			Out.Cover = Mix1(Lies * (1.0f - max(Grains, 0.65f * max(Turf, Tussocks))), 1.0f, Bush);
			// (pale stones lie on the ground between the scrub, the lightest of its picture, where the land has them: Under.w
			// over 1 says how many)
			float Stone = Scrub * Here * Mix1(1.0f, Off, Growth) * (1.0f - Shown) * Clamp01(Under.w - 1.0f) * Clamp01((Over.w - 0.86f) / 0.05f) * Clamp01(Tone.w / 0.14f);
			Out.Paint = float3(Mix1(Out.Paint.x, 0.55f, Stone), Mix1(Out.Paint.y, 0.515f, Stone), Mix1(Out.Paint.z, 0.435f, Stone));
			// (dry land has no patches but the wind's)
			if (Thorny > 0.5f) Out.Even = Mix1(Out.Even, 1.5f - 0.3f * Turf, Here);
			Out.Even = max(Out.Even, Tussocks * Here * Clamp01(12.0f * Tone.w));
		}
		// (the soil a shell threw lies in clods, great and small, on its bowl's sides as on its rim: painted smooth it was a lip
		// of clay round a well)
		// (and so does what a plough turned over: without them its furrows, painted on flat ground, were the grain of a plank)
		float Tilled = K > 2.5f && K < 3.5f && (How.x < 0.5f || How.x > 1.5f) ? 0.85f * Natural * Clamp01((Edge * 15.9375f - 0.7f) / 1.2f) : 0.0f;
		float Clods = max(max(Lit.x > 0.01f ? 1.0f - Natural : 0.0f, 0.8f * Mud), Tilled);
		if (Clods > 0.02f && Pixel < 0.12f)
		{
			float3 Big = Clod(Place, 0.31f, 3.0f, 0.24f, Pixel);
			float3 Mid = Clod(float2(0.8f * Place.x - 0.6f * Place.y, 0.6f * Place.x + 0.8f * Place.y), 0.141f, 47.0f, 0.5f, Pixel);
			Mid = float3(0.8f * Mid.x + 0.6f * Mid.y, 0.8f * Mid.y - 0.6f * Mid.x, Mid.z);
			float3 Few = Clod(Place, 0.058f, 89.0f, 0.62f, Pixel);
			float Past = 1.0f - 0.75f * Clamp01(4.0f * (abs(Big.x) + abs(Big.y)));
			// (and gone before the pixel is too broad for them, or that breadth is a line across the field)
			float Light = Mix1(1.0f, Big.z * Mix1(1.0f, Mid.z, 0.8f) * Mix1(1.0f, Few.z, 0.55f) * 1.12f, Clods * Clamp01((0.12f - Pixel) / 0.07f));
			Out.Paint = float3(Out.Paint.x * Light, Out.Paint.y * Light, Out.Paint.z * Light);
			Out.Lean = float2(Out.Lean.x + Clods * (Big.x + Past * (Mid.x + 0.6f * Few.x)), Out.Lean.y + Clods * (Big.y + Past * (Mid.y + 0.6f * Few.y)));
		}
		// (a street: on what is torn up in it, as much as is left of the ground there)
		if (K > 4.5f && K < 5.5f) Out = Paved(Out, Near, (Edge * 255.0f - 128.0f) / 16.0f, Lit.x > 0.01f ? Natural : 1.0f, Place, Steps, Pixel);
		return Out;
	}

	// The rank grass from above, blade by blade (T_LandSward, 32 m square: x the steppe's feather grass, y a hay meadow, z a
	// grazed pasture's clumps, w how much of what is seen is pale tops). What the ground's colour is multiplied by. Deep:
	// metres from the eye; Slant: how many times longer than wide a pixel lies on the ground, so how flat one looks over it:
	// from low down only the tops are seen, one behind the other, never the ground between.
	float3 Sward(float4 Near, float4 Read, float Lie, float Up, float Worn, float Rows, float Deep, float Slant)
	{
		float Whole = floor(Near.x * 255.0f + 0.5f);
		float Cover = floor(Whole / 16.0f) / 15.0f;
		float Awns = Awned(Near);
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
	// there (T_LandGrain, 0.5 "as painted"); Ours: 1 where the field's own ground is seen, 0 on soil thrown or torn (Laid's Even).
	float3 Tint(float4 Near, float4 Said, float4 Read, float PatchA, float PatchB, float Up, float Rows, float Headland, float Lanes, float Green, float Across, float Pixel, float Longest, float Slant, float Deep, float Worn, float Fine, float Ours)
	{
		float K = Kind(Near);
		float3 Out = float3(1.0f, 1.0f, 1.0f);
		// (a meadow, a street and a lane have no rows: there all of this comes to one, and is not asked)
		float On = Rowed(Near);
		if (On > 0.5f)
		{
			float Beet = K > 6.5f ? 1.0f : 0.0f;
			float Mown = K > 5.5f ? 1.0f - Beet : 0.0f;
			float R = K < 1.5f ? Read.x : (K < 2.5f || Mown > 0.5f ? Read.y : (K < 3.5f ? Read.z : Read.w));
			// (corn and hay: each pass its own tone, and the first rounds along the field's edge; the patches of the lie fade
			// the rows on a stubble or a ploughed field, and hardly on standing corn, whose lines run on unbroken)
			float Corn = K > 0.5f && K < 1.5f ? 1.0f : 0.0f;
			float Hay = K > 1.5f && K < 2.5f ? 1.0f : Mown;
			float Breadth = Mix1(2.6667f, 1.6f, Hay);
			float Rim = Said.w * 255.0f / 16.0f;
			float In = Clamp01((Rim - 3.0f * Breadth) / 0.5f);
			float Drilled = Corn + Hay;
			float Passes = 1.0f;
			if (Drilled > 0.5f)
			{
				Passes = Strip(Across, Breadth, Way(Near), Pixel);
				if (In < 1.0f)
				{
					Passes = Mix1(Strip(Rim + 400.0f * Breadth, Breadth, Way(Near), Pixel), Passes, In);
					R = Mix1(Rounds(Rim, Breadth, Pixel) + 0.3f * (R - 0.5f) + 0.35f * (PatchA - 0.5f), R, In);
				}
			}
			// (a point of the picture is as broad as a hand: at a man's feet its furrows would be a blur of dark bars. The ground's
			// own grain breaks them there into lumps, light where one stands and dark between, and they are fainter: the clods,
			// the stubble and the stalks stand there themselves)
			float Close = Clamp01(1.4f - Longest / max(0.03f * Slant, 0.0001f));
			float Lumps = Clamp01(0.5f + 1.2f * (R - 0.5f) + 2.2f * (Fine - 0.5f));
			R = Mix1(R, 0.5f + 0.75f * (Lumps - 0.5f), Close);
			// (a meadow is not stubble: the hay is off it and the grass comes up again through what the rake left, so of the
			// swaths a breath is left, a little yellower where the wisps lie. As strong as stubble's they stood as rows of pale
			// dashes on Normandy's green)
			float Told = (R - 0.5f) * 2.0f * Rows * Mix1(0.5f + PatchB, 1.0f, 0.7f * Corn) * Up * On * (1.0f - 0.76f * Mown);
			// (looked at flat, over furrows that lie across the view, only their crests are seen, one behind the other, and never the
			// dark between: at a man's eye level a ploughed field's rows were a plank's grain. Along them one sees to the ground)
			float Tilled = K > 2.5f && K < 3.5f ? 1.0f : 0.0f;
			Told = Told * (1.0f - 0.8f * Tilled * Clamp01((Slant - 1.3f) / 4.0f) * Clamp01(1.4f * Pixel / max(Longest, 0.0001f) - 0.2f));
			// (and at the edge they run out: a garden's bed ends along its path, not in squares of the map's)
			float Bed = Clamp01((Rim - 0.95f) / 0.6f);
			Told = Told * Bed;
			float Row = 1.0f + Told;
			Row = Row * Mix1(1.0f, Passes, Drilled * Up * Rows);
			// (the plough and the drill turn short of the edge: a metre or so of rank grass and weeds, frayed)
			float Edge = Said.w * 255.0f / 16.0f + (PatchA - 0.5f) * 1.6f;
			float Rough = Clamp01((1.5f - Edge) / 1.1f) * Headland * On * (1.0f - Bedded(Near));
			float Wisp = 0.55f * Told * Mown;
			float3 Told3 = float3(Row * (1.0f + Wisp), Row, Row * (1.0f - Wisp));
			if (Beet > 0.5f)
			{
				// (beet: round the eye it stands there itself, and the ground is the hoed soil it stands in, darker under its
				// leaves. Past that its leaves are drawn, soil between the rows; looked at flat, only leaves are seen)
				float Leaf = Clamp01(0.5f + 2.4f * (R - 0.5f));
				float Beyond = Clamp01((Deep - 34.0f) / 12.0f);
				float Shut = Mix1(0.24f + 0.76f * Leaf, 1.0f, 0.78f * Clamp01((Slant - 4.0f) / 14.0f)) * Beyond;
				float Under = 1.0f - 0.36f * Leaf * (1.0f - Beyond);
				// (a leaf's green made into soil: on soil that a shell threw, brown already, it came out wine-red)
				float How = Up * (1.0f - Worn) * Clamp01(Ours) * Bed;
				Told3 = float3(Mix1(1.0f, Mix1(1.11f * Under, 0.80f, Shut), How), Mix1(1.0f, Mix1(0.87f * Under, 1.10f, Shut), How), Mix1(1.0f, Mix1(1.02f * Under, 0.80f, Shut), How));
			}
			Out = float3(Mix1(Told3.x, 0.62f, Rough), Mix1(Told3.y, 0.80f, Rough), Mix1(Told3.z, 0.55f, Rough));
		}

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
			// (where streets meet the points say no width, as the two would be told apart wrongly: the tracks and the verge run
			// out softly before the last point that says one, never in a square of the map's)
			float Goes = Kind(Near) > 0.5f ? 1.0f : Clamp01(2.4f * (Said.y * 51.0f / Half - 0.55f));
			Track = Track * Goes;
			float Rank = max(Verge, Crown) * Lanes * Goes;
			// (far off the verge is a faint darker line beside the dust, not two green ones)
			Green = Green * Clamp01(1.6f - 0.5f * Longest);
			Rank = Rank * Mix1(1.0f, 0.55f, Clamp01(0.5f * Longest - 0.6f));
			float Pale = 1.0f + 0.32f * Track;
			Out = float3(Out.x * Pale * Mix1(1.0f, Mix1(0.86f, 0.55f, Green), Rank), Out.y * Pale * Mix1(1.0f, Mix1(0.85f, 0.74f, Green), Rank), Out.z * Pale * Mix1(1.0f, Mix1(0.83f, 0.42f, Green), Rank));
		}
		return Out;
	}

	// ---- The ground in the rain.

	// The rings that drops make on standing water: one to a cell of a lattice, each spreading from a place of its own and
	// dying away, and then another. How the water leans, east and north. Fall: how hard it rains, 0 to 1; Time: seconds.
	float2 Rings(float2 Place, float Cell, float Salt, float Time, float Fall)
	{
		float X = floor(Place.x / Cell);
		float Y = floor(Place.y / Cell);
		float Beat = Time * 1.6f + 7.0f * Dice(X + Salt, Y);
		float Nth = floor(Beat);
		float Age = Beat - Nth;
		Nth = Nth - 64.0f * floor(Nth / 64.0f);
		float A = Dice(X + 3.0f * Nth, Y + Salt);
		float B = Dice(X + Salt, Y + 5.0f * Nth);
		float On = Dice(X + 7.0f * Nth, Y + 11.0f) < 0.25f + 0.65f * Fall ? 1.0f : 0.0f;
		float East = Place.x - (X + 0.32f + 0.36f * A) * Cell;
		float North = Place.y - (Y + 0.32f + 0.36f * B) * Cell;
		float Far = max(sqrt(East * East + North * North), 0.0005f);
		float Off = (Far - 0.42f * Cell * Age) / (0.055f * Cell + 0.03f * Cell * Age);
		float Lean = On * (1.0f - Age) * (1.0f - Age) * sin(3.2f * Off) * Clamp01(1.0f - 0.16f * Off * Off) * Clamp01((0.32f * Cell - Far) / (0.06f * Cell) + 1.0f);
		return float2(Lean * East / Far, Lean * North / Far);
	}

	// How much of the ground's low places holds water there, 0 to 1 on the whole: a street's gutters and its worn hollows, a
	// lane's wheel ruts, ploughed land between its furrows, trodden and bare earth; none in standing corn, which drinks it,
	// and hardly any in grass.
	float Standing(float4 Near, float4 Said, float4 Read, float Rim, float Natural, float Green, float Worn, float PatchA)
	{
		float K = Kind(Near);
		float Share = 0.17f * (1.0f - Green) + 0.24f * Worn + 0.012f;
		if (K > 0.5f) Share = 0.0f;
		if (K > 1.5f) Share = 0.05f;
		if (K > 2.5f) Share = 0.17f + 0.6f * (0.5f - Read.z);
		if (K > 3.5f) Share = 0.08f;
		if (K > 5.5f) Share = 0.02f;
		float Half = LaneHalf(Near);
		if (Half > 0.1f)
		{
			float D = abs(Said.z * 255.0f - 128.0f) / 16.0f + (PatchA - 0.5f) * 0.5f;
			float Off = abs(D - (Half > 2.9f ? Half * 0.48f : 0.0f));
			Share = Mix1(Share, 0.10f + 0.58f * Clamp01(1.25f - abs(Off - 0.78f) / 0.40f), Clamp01((Half + 0.4f - D) / 0.4f));
		}
		if (K > 4.5f && K < 5.5f) Share = Rim < -1.6f ? 0.20f : (Rim < 0.0f ? 0.07f : 0.15f + 0.30f * Clamp01(1.0f - abs(Rim - 0.45f) / 0.55f));
		return Mix1(0.16f, Share, Natural);
	}

	// The open sky's light toward Way (its up): Low at the skyline, w how fast it falls off with height, High overhead.
	float3 Heavens(float Up, float4 Low, float4 High)
	{
		float T = exp(-max(Up, 0.0f) * Low.w);
		return float3(High.x + (Low.x - High.x) * T, High.y + (Low.y - High.y) * T, High.z + (Low.z - High.z) * T);
	}

	// The ground as rain leaves it, from what it was dry. Water stands in its low places, crisp at its edge, with a rim of
	// sodden earth; a film of it lies on all the rest, most on a street's setts, least on grass; both give the sky back, the
	// more the flatter one looks along them, but for what stands round about (the trees; a street's houses, seen across it).
	// Paint: light, not as a mesh keeps it. Facing: the dry ground's, with all its grain; Up: how level the ground itself lies, its own
	// facing's height. Ray: from the eye to the place. Natural: 0 on torn soil. Read: what lies in rows there. Bare: how much
	// of the ground no sand hides. Fine: how light its grain is. Rain: how wet the ground is, how hard it rains, the seconds; w how strong the mirror is. Low, High: Heavens'.
	FLandWet Wetted(float3 Paint, float3 Facing, float Up, float3 Ray, float4 Near, float4 Said, float4 Read, float Natural, float Bare, float Green, float Worn, float Fine, float PatchA, float2 Place, float Pixel, float4 Rain, float4 Low, float4 High)
	{
		FLandWet Out;
		float K = Kind(Near);
		float Street = K > 4.5f && K < 5.5f ? 1.0f : 0.0f;
		float Rim = Street > 0.5f ? (Said.w * 255.0f - 128.0f) / 16.0f : 0.0f;
		float Road = Street * Clamp01((Rim + 1.6f) / 0.2f);
		float Wet = Clamp01(Rain.x);

		// Where water stands: how low a place lies, 0 to 1, each about as often as the next, against how much of it is under.
		// (None stands in standing corn or on a slope: there it is not asked. And where the broad shapes alone lie too high for
		// water and for its sodden rim, the fine ones, which only lift them, are not asked either.)
		float Flat = Clamp01((Up - 0.982f) / 0.014f);
		float Share = Standing(Near, Said, Read, Rim, Natural, Green, Worn, PatchA) * Flat * Bare * (0.35f + 0.95f * Wet);
		float Edge = 0.010f + 0.9f * Pixel;
		float High1 = 1.0f;
		if (Share > 0.0f)
		{
			float Grain = 0.05f * (Fine - 0.5f) * Clamp01(1.5f - Pixel / 0.02f);
			float Lies = 0.40f * Lump(Place.x * 0.19f + 3.0f, Place.y * 0.19f) + 0.30f * Lump(Place.y * 0.57f, Place.x * 0.57f + 19.0f);
			High1 = Clamp01(0.5f + 2.8f * (Lies - 0.5f)) + Grain;
			if (High1 < Share + max(0.10f, 0.5f * Edge))
			{
				Lies = Lies + 0.19f * Lump(Place.x * 1.9f, Place.y * 1.9f + 41.0f) + 0.11f * Lump(Place.y * 5.3f + 7.0f, Place.x * 5.3f);
				High1 = Clamp01(0.5f + 2.8f * (Lies - 0.5f)) + Grain;
			}
		}
		float Under = Share - High1;
		float Pool = Clamp01(Under / Edge + 0.5f) * Clamp01(40.0f * Share);
		Pool = Mix1(Pool, Share, Clamp01(0.8f * Pixel / 1.2f - 0.6f));
		float Sodden = Clamp01(1.0f + Under / 0.10f) * Clamp01(20.0f * Share) * (1.0f - Pool) * Clamp01(1.6f - Pixel);

		// What is under it: darker, and through a hand of water the bed, browned by what the water carries.
		float Dark = 1.0f - Wet * (0.50f * Road + 0.26f * (1.0f - Road) * (1.0f - Green) + 0.10f * Green);
		Dark = Dark * (1.0f - 0.34f * Sodden);
		float Deep = Clamp01(Under / 0.12f);
		float Silty = 0.35f + 0.4f * Deep; // (stirred up out of the same soil: pale over clay, all but black over black earth)
		float3 Bed = float3(Mix1(0.62f * Paint.x, 0.34f * Paint.x + 0.020f, Silty), Mix1(0.60f * Paint.y, 0.32f * Paint.y + 0.017f, Silty), Mix1(0.56f * Paint.z, 0.28f * Paint.z + 0.012f, Silty));
		Out.Paint = float3(Mix1(Paint.x * Dark, Bed.x, Pool), Mix1(Paint.y * Dark, Bed.y, Pool), Mix1(Paint.z * Dark, Bed.z, Pool));

		// Which way it faces: the wet stones and clods as they lie, their finest grain filled; the water level, but for the rings.
		float Close = Clamp01(1.6f - Pixel / 0.009f);
		// (the rings only on water, and only as near as they are seen: past that they are nought)
		float RingsHow = 0.30f * Close * Clamp01(3.0f * Rain.y);
		float2 Ring = float2(0.0f, 0.0f);
		float2 More = float2(0.0f, 0.0f);
		if (Pool * RingsHow > 0.0f)
		{
			Ring = Rings(Place, 0.17f, 0.0f, Rain.z, Rain.y);
			More = Rings(float2(Place.y + 5.31f, Place.x + 1.77f), 0.23f, 29.0f, Rain.z, Rain.y);
		}
		float3 Film = float3(0.72f * Facing.x, 0.72f * Facing.y, Facing.z);
		float3 N = float3(Mix1(Film.x, RingsHow * (Ring.x + More.y), Pool), Mix1(Film.y, RingsHow * (Ring.y + More.x), Pool), Mix1(Film.z, 1.0f, Pool));
		float Size = max(sqrt(N.x * N.x + N.y * N.y + N.z * N.z), 0.0001f);
		N = float3(N.x / Size, N.y / Size, N.z / Size);
		Out.Facing = N;

		// How much of the sky it gives back: a sheet of water by how flat one looks along it, less where the drops break it up;
		// a wet stone or clod is a rougher mirror, and grass hardly one.
		float Meets = Clamp01(-(Ray.x * N.x + Ray.y * N.y + Ray.z * N.z));
		float T = 1.0f - max(Meets, 0.05f * (1.0f - Pool));
		float Steep = T * T * T * T;
		float Broken = (1.0f - Close) * (0.05f + 0.10f * Rain.y);
		float Sheet = 0.021f + 0.979f * Steep / (1.0f + 9.0f * Broken);
		float Skin = (0.80f * Road + 0.42f * (1.0f - Road) * (1.0f - Green) + 0.10f * Green * (1.0f - Road)) * (1.0f + 0.5f * Sodden);
		float Coat = Wet * Bare * min(Skin, 0.9f) * (0.030f + 0.95f * Steep / (1.0f + 0.9f * (1.0f - Road)));
		float Mirror = Mix1(Coat, Sheet, Pool) * Rain.w;

		// What it gives back: the sky, or the dark of what stands about, higher across a street than along it.
		float Turn = 2.0f * (Ray.x * N.x + Ray.y * N.y + Ray.z * N.z);
		float3 Off = float3(Ray.x - Turn * N.x, Ray.y - Turn * N.y, Ray.z - Turn * N.z);
		float Level = max(sqrt(Off.x * Off.x + Off.y * Off.y), 0.0001f);
		float Angle = Way(Near);
		float Across = abs(Off.x * cos(Angle) + Off.y * sin(Angle)) / Level;
		float Shade = Clamp01(1.5f - (0.3f * Paint.x + 0.59f * Paint.y + 0.11f * Paint.z) / 0.045f);
		float Stands = Mix1(0.045f + 0.30f * Shade, 0.06f + 0.62f * Across * Across, Street);
		float Soft = Mix1(0.16f, 0.03f + 0.2f * Broken, Pool);
		float Over = max(Off.z, 0.0f) + Mix1(0.11f, 0.0f, Pool);
		// (its ragged top only where it is met: over the highest of it all is sky, under the lowest none)
		float Open = Clamp01((Over - 1.35f * Stands) / Soft + 0.5f);
		if (Open < 1.0f && (Over - 0.65f * Stands) / Soft > -0.5f)
		{
			float Ragged = Stands * (0.65f + 0.7f * Lump(Place.x * 0.7f + 11.0f * Off.x, Place.y * 0.7f + 11.0f * Off.y));
			Open = Clamp01((Over - Ragged) / Soft + 0.5f);
		}
		float3 Sky = Heavens(max(Off.z, 0.0f) + 0.5f * Soft, Low, High);
		float Given = Mirror * (0.20f + 0.80f * Open);
		Out.Shine = float3(Sky.x * Given, Sky.y * Given, Sky.z * Given);
		Out.Paint = float3(Out.Paint.x * (1.0f - Mirror), Out.Paint.y * (1.0f - Mirror), Out.Paint.z * (1.0f - Mirror));

		// The drops that burst on hard ground, a spark each for a moment, close by (past that they are nought).
		if (Pixel < 0.012f && Rain.y > 0.0f)
		{
			float Cell = 0.09f;
			float X = floor(Place.x / Cell);
			float Y = floor(Place.y / Cell);
			float Nth = floor(Rain.z * 11.0f + 13.0f * Dice(X, Y + 5.0f));
			Nth = Nth - 64.0f * floor(Nth / 64.0f);
			float Lands = Dice(X + 5.0f * Nth, Y + 3.0f * Nth + 17.0f) < 0.10f * Rain.y ? 1.0f : 0.0f;
			float De = Place.x - (X + 0.25f + 0.5f * Dice(X + Nth, Y)) * Cell;
			float Dn = Place.y - (Y + 0.25f + 0.5f * Dice(X, Y + Nth)) * Cell;
			float Spark = Lands * Clamp01(1.4f - (De * De + Dn * Dn) / 0.00008f) * Clamp01(1.5f - Pixel / 0.008f) * (1.0f - Pool) * (1.0f - 0.7f * Green);
			Out.Shine = float3(Out.Shine.x + 0.20f * Spark * Low.x, Out.Shine.y + 0.20f * Spark * Low.y, Out.Shine.z + 0.20f * Spark * Low.z);
		}
		Out.Rough = Mix1(1.0f - 0.45f * Wet * min(Skin, 0.9f), 0.32f, Pool);
		return Out;
	}
};
