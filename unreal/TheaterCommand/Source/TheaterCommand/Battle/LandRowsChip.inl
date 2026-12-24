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

	// What the ground's colour is multiplied by. Read: T_LandRows there. PatchA, PatchB: the field's lie (T_LandLie's own
	// value at its two sizes), which frays the edges and lets the rows show here more and there less. Up: 1 where the
	// ground faces up. How strong the rows are, the grass at the field's edge and the lane's tracks; and how green a lane's
	// verge grows (FieldMap::LaneGreen).
	float3 Tint(float4 Near, float4 Said, float4 Read, float PatchA, float PatchB, float Up, float Rows, float Headland, float Lanes, float Green)
	{
		float K = Kind(Near);
		float R = K < 1.5f ? Read.x : (K < 2.5f ? Read.y : (K < 3.5f ? Read.z : Read.w));
		float On = K > 0.5f && K < 4.5f ? 1.0f : 0.0f;
		float Row = 1.0f + (R - 0.5f) * 2.0f * Rows * (0.5f + PatchB) * Up * On;
		// (the plough and the drill turn short of the edge: a metre or so of rank grass and weeds, frayed)
		float Edge = Said.w * 255.0f / 16.0f + (PatchA - 0.5f) * 1.6f;
		float Rough = Clamp01((1.5f - Edge) / 1.1f) * Headland * On;
		float3 Out = float3(Mix1(Row, 0.62f, Rough), Mix1(Row, 0.80f, Rough), Mix1(Row, 0.55f, Rough));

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
			float Pale = 1.0f + 0.32f * Track;
			Out = float3(Out.x * Pale * Mix1(1.0f, Mix1(0.86f, 0.55f, Green), Rank), Out.y * Pale * Mix1(1.0f, Mix1(0.85f, 0.74f, Green), Rank), Out.z * Pale * Mix1(1.0f, Mix1(0.83f, 0.42f, Green), Rank));
		}
		return Out;
	}
};
