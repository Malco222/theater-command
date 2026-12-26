// WHAT BUILDINGS, WALLS AND BRIDGES ARE MADE OF, ON THE CHIP (release 2, the row "wallwork"; Brian, 24 December 2026: "Make
// it look great"): the one text that M_LandWall's Custom node holds (Tools/build_content.py, build_map_surface with walls)
// and that the cloud's painter (Tools/land_field/land_field_picture.cpp) compiles as C++ through Tools/fleet_sea/chip.h's
// stand-ins, so that the walls seen in the cloud's pictures are the walls the Mac draws. The common part of C++ and HLSL
// only: float to float4 by name (.x, no .xyz), plain functions, no loops. Pictures are read through LT_READ and LT_READ_LOD.
//
// LandField builds sheds, garden walls, bridges, river walls and footings itself, painted point by point: each face was one
// smooth paint. Now each point also says what it is made of (the mesh's alpha, LandField's Mesh::Marks), and this text lays
// that on it, at its true size, by where the point stands in the field: how far along the wall and how high up it.
//   Code   (8 x what + 4) / 255. 1: nothing said, the paint as it is
//          0 daub or plaster, limewashed   1 fieldstones, laid dry or in lime   2 squared blocks   3 brick
//          4 slates or shingles            5 flat clay tiles                    6 thatch           7 boards, up the face
//          8 charred wood                  9 broken stuff: rubble, a wall's core, a lump          10 setts
//          11 cut stone: a coping, a row of slabs      12 wood, one plank or beam   13 sacking        14 cut stone, one block
//          15 lime render: rain-streaked, chipped to its undercoat, no clay under it                  16 wood that lies level
//          17 loose stuff: ash, dust, dug earth, a few stones and bits of brick in it
//          18 a wattle fence from afar: rods woven in and out of stakes
// It says what paint lies there (Paint, in the vertex colours' own numbers), how the face leans (Lean, added to the mesh's
// facing: the field's east, north and up) and how dull it is (Rough, times the ink's own).
// The pictures are Tools/land_look/make_wall_textures.py's: T_LandStone (Stone) and T_LandDaub (Daub).
struct LandWallLook
{
	float3 Paint;
	float3 Lean;
	float Rough;
};

// One stone of a heap: how far inside its edge the place lies (metres, less than nothing beside it), its two numbers, and
// which way its nearest edge is.
struct LandWallStone
{
	float In;
	float Tone;
	float Odd;
	float2 To;
};

struct LandWallFns
{
	float2 Two(float X, float Y) { return float2(X, Y); }
	float3 Mixed(float3 A, float3 B, float T) { return A + (B - A) * T; }
	float Part(float X) { return X - floor(X); }
	float Is(float What, float Kind) { return abs(What - Kind) < 0.5f ? 1.0f : 0.0f; }

	// (a number of its own for each stone, slate or board, 0 to 1, by which it is: whole numbers in)
	float Turned(float X) { return X - 289.0f * floor(X / 289.0f); }
	float Lot(float A, float B)
	{
		float P = Turned(A);
		P = Turned((34.0f * P + 1.0f) * P);
		P = Turned(P + Turned(B));
		P = Turned((34.0f * P + 1.0f) * P);
		return Part(P * 0.0243902439f);
	}

	// (which way the wall runs, of eight: a face that bends a little from point to point still counts its stones on from one
	// place, where its own direction would throw them about)
	float2 Along(float X, float Y)
	{
		float A = abs(X), B = abs(Y);
		float Big = max(A, B), Small = min(A, B);
		float C = Small < 0.19891f * Big ? 1.0f : Small < 0.66818f * Big ? 0.9238795f : 0.7071068f;
		float S = Small < 0.19891f * Big ? 0.0f : Small < 0.66818f * Big ? 0.3826834f : 0.7071068f;
		float Gx = A < B ? S : C, Gy = A < B ? C : S;
		return Two(X < 0.0f ? -Gx : Gx, Y < 0.0f ? -Gy : Gy);
	}

	// (how much of the pixel a joint covers whose middle is D metres off, Half wide either way, Foot the pixel's own width)
	float Joint(float D, float Half, float Foot)
	{
		float F = max(Foot, 0.0012f);
		return saturate((Half - D) / F + 0.5f) * saturate(2.0f * Half / F);
	}

	// (where the stone of a cell lies from the place asked for, in cells; each row stands on its own from the last)
	float2 Lies(float2 P, float Row, float Next)
	{
		float X = P.x + 0.5f * Row + 0.4f * Lot(Row, 17.0f);
		float Col = floor(X - 0.5f) + Next;
		return Two(Col + 0.5f + 0.52f * (Lot(Col, Row + 31.0f) - 0.5f) - X, Row + 0.5f + 0.52f * (Lot(Col + 71.0f, Row) - 0.5f) - P.y);
	}
	float2 Numbers(float2 P, float Row, float Next, float Salt)
	{
		float Col = floor(P.x + 0.5f * Row + 0.4f * Lot(Row, 17.0f) - 0.5f) + Next;
		return Two(Lot(Col + Salt, Row + 5.0f), Lot(Col + 113.0f, Row + Salt));
	}
	// (from a stone at N to one at K: how far off their common edge is)
	float Edge(float2 N, float2 K)
	{
		float X = K.x - N.x, Y = K.y - N.y;
		return 0.5f * (K.x * K.x + K.y * K.y - N.x * N.x - N.y * N.y) / max(sqrt(X * X + Y * Y), 0.0001f);
	}
	/* Broken stones thrown on a heap, one size of them: straight-edged and many-sided, as stone breaks. Of the four that lie
	 * about the place, the nearest, and the nearest of the edges it has in common with the others. */
	LandWallStone Stone1(float2 Place, float Cell, float Few, float Salt)
	{
		float2 P = Two(Place.x / Cell, Place.y / Cell);
		float Row = floor(P.y - 0.5f);
		float2 A = Lies(P, Row, 0.0f), B = Lies(P, Row, 1.0f), C = Lies(P, Row + 1.0f, 0.0f), D = Lies(P, Row + 1.0f, 1.0f);
		float DA = A.x * A.x + A.y * A.y, DB = B.x * B.x + B.y * B.y, DC = C.x * C.x + C.y * C.y, DD = D.x * D.x + D.y * D.y;
		float Up = min(DC, DD) < min(DA, DB) ? 1.0f : 0.0f;
		float Next = Up > 0.5f ? (DD < DC ? 1.0f : 0.0f) : (DB < DA ? 1.0f : 0.0f);
		float2 N = Up > 0.5f ? (Next > 0.5f ? D : C) : (Next > 0.5f ? B : A);
		// (the other three: the one beside it, and the two of the other row)
		float2 K1 = Up > 0.5f ? (Next > 0.5f ? C : D) : (Next > 0.5f ? A : B);
		float2 K2 = Up > 0.5f ? A : C, K3 = Up > 0.5f ? B : D;
		float E1 = Edge(N, K1), E2 = Edge(N, K2), E3 = Edge(N, K3), E = min(E1, min(E2, E3));
		float2 K = E1 <= E ? K1 : E2 <= E ? K2 : K3;
		float X = K.x - N.x, Y = K.y - N.y, Long = max(sqrt(X * X + Y * Y), 0.0001f);
		float2 No = Numbers(P, Row + Up, Next, Salt);
		LandWallStone Out;
		// (no stone fills its room, and in some rooms lies none)
		Out.In = (E - 0.035f - 0.13f * No.x) * Cell - (No.y > Few ? 9.0f : 0.0f);
		Out.Tone = No.x;
		Out.Odd = No.y / Few;
		Out.To = Two(X / Long, Y / Long);
		return Out;
	}

	// (how dark it is beside a stone: under one side of it more than under the other, so it stands up out of the heap)
	float Beside(LandWallStone S, float Reach) { return saturate(1.0f + S.In / Reach) * (0.62f + 0.38f * (0.6f * S.To.x - 0.8f * S.To.y)); }

	// At: the place in metres, east, north and up; Facing: the mesh's own; Ax, Ay: how At changes over the picture's pixel;
	// Own: the point's paint. How: how strong the relief is, how much of the wash is gone, how far stone from stone in tone, how
	// wet the rain has made it (the row "falling"; 0 in the dry).
	LandWallLook Look(float3 At, float3 Facing, float3 Ax, float3 Ay, float Code, float3 Own, float4 How, LT_TEXTURE(Stone), LT_TEXTURE(Daub))
	{
		LandWallLook Out;
		Out.Paint = Own;
		Out.Lean = float3(0.0f, 0.0f, 0.0f);
		Out.Rough = 1.0f;
		float What = floor(Code * 31.875f), Said = Code > 0.99f ? 0.0f : 1.0f;
		// (snow lies on it: nothing of it shows)
		Said = Said * (1.0f - saturate((0.30f * Own.x + 0.59f * Own.y + 0.11f * Own.z - 0.76f) * 10.0f) * saturate((Facing.z - 0.2f) * 5.0f));
		// (nothing to show, and no rain to wet it: its paint as it is)
		if (Said <= 0.0f && How.w <= 0.0f)
		{
			return Out;
		}
		// (what it is made of: one of these is 1. Whatever only one kind has is worked out behind that kind's own "if")
		float Lime = Is(What, 0.0f), Coat = Is(What, 15.0f), Field = Is(What, 1.0f), Block = Is(What, 2.0f), Brick = Is(What, 3.0f), Slate = Is(What, 4.0f), Tile = Is(What, 5.0f);
		float Thatch = Is(What, 6.0f), Lying = Is(What, 16.0f), Wood = Is(What, 12.0f) + Lying, Hewn = Is(What, 14.0f), Board = Is(What, 7.0f) + Wood, Char = Is(What, 8.0f), Loose = Is(What, 17.0f), Broken = Is(What, 9.0f) + Loose, Sett = Is(What, 10.0f), Cut = Is(What, 11.0f) + Hewn, Sack = Is(What, 13.0f), Wattle = Is(What, 18.0f);
		// (one plank or one block: its grain and no joints)
		float Many = 1.0f - Wood - Hewn;

		// Along the wall and up it. What lies flat is read by the field's own east and north (a heap's slopes too).
		float Level = sqrt(max(Facing.x * Facing.x + Facing.y * Facing.y, 0.000001f)), Flat = Level < 0.35f + 0.37f * Broken + 0.35f * (Sack + Wood) ? 1.0f : 0.0f;
		float2 Way = Along(-Facing.y, Facing.x);
		// (a slope's length for its height, where it is one plane; on what is round that would draw the picture out in rings)
		float Steep = Level > 0.955f || Broken + Sack + Wood + Char > 0.5f ? 1.0f : 1.0f / max(Level, 0.35f);
		float2 Uv = Two(lerp(At.x * Way.x + At.y * Way.y, At.x, Flat), lerp(At.z * Steep, At.y, Flat));
		float2 Gx = Two(Ax.x, Ax.y), Gy = Two(Ay.x, Ay.y);
		if (Flat < 0.5f)
		{
			Gx = Two(Ax.x * Way.x + Ax.y * Way.y, Ax.z * Steep);
			Gy = Two(Ay.x * Way.x + Ay.y * Way.y, Ay.z * Steep);
		}
		// (a beam, a joist, a log of a wall lies along it, and its grain with it)
		float Across = Lying * (1.0f - Flat);
		if (Across > 0.5f)
		{
			Uv = Two(lerp(Uv.x, Uv.y, Across), lerp(Uv.y, Uv.x, Across));
			Gx = Two(Gx.y, Gx.x);
			Gy = Two(Gy.y, Gy.x);
		}
		float2 Foot = Two(abs(Gx.x) + abs(Gy.x), abs(Gx.y) + abs(Gy.y));

		// The clouds and the broad stains it weathers in, and the rain's streaks down it (render has them in the dry too).
		float4 Clouds = LT_READ_LOD(Daub, Two(Uv.x * 0.043f + 0.31f, Uv.y * 0.061f), 3.0f), Wide = LT_READ_LOD(Daub, Two(Uv.x * 0.0117f, Uv.y * 0.0171f + 0.47f), 4.0f);
		float Cloud = Clouds.z - 0.5f, Broad = Wide.z - 0.5f, Streaks = 0.0f;
		if (Coat > 0.5f || How.w > 0.0f)
		{
			Streaks = LT_READ_LOD(Daub, Two(Uv.x * 0.83f + 0.19f, Uv.y * 0.036f), 1.0f).z - 0.5f;
		}

		if (Said > 0.0f)
		{
			// The pictures. Stones (fieldstones, squared blocks, char's cracks, broken stuff; no other kind asks for them): at
			// their size; squared blocks larger, char's cracks far smaller, broken stuff its own way. Two places of the one
			// picture, changing over along a wandering line, or it would come round every 2.4 m: where only the one shows, only
			// that one is read.
			float Stones = Field + Block;
			float4 L = float4(0.5f, 0.5f, 0.5f, 0.0f);
			float Size = 0.41667f * (1.0f + Block * -0.32f + Char * 5.5f + Broken * 2.1f);
			if (Stones + Char > 0.5f)
			{
				float Over = saturate(Cloud * 30.0f + 0.5f);
				if (Over < 1.0f)
				{
					L = LT_READ(Stone, Two(Uv.x * Size, Uv.y * Size), Two(Gx.x * Size, Gx.y * Size), Two(Gy.x * Size, Gy.y * Size));
				}
				if (Over > 0.0f)
				{
					float4 M = LT_READ(Stone, Two(Uv.x * Size + 0.371f, Uv.y * Size + 0.613f), Two(Gx.x * Size, Gx.y * Size), Two(Gy.x * Size, Gy.y * Size));
					L = L + (M + L * -1.0f) * Over;
				}
			}
			if (Broken > 0.5f)
			{
				// (broken stuff lies in no courses: its two are turned askew, the second larger, and whichever has a stone there
				// lies on top of the other)
				float C1 = 1.0f - 0.18f, S1 = 0.5724f, C2 = 1.0f - 1.66f, S2 = 0.7513f, Size2 = Size * (1.0f - 0.36f);
				L = LT_READ(Stone, Two((C1 * Uv.x + S1 * Uv.y) * Size, (C1 * Uv.y - S1 * Uv.x) * Size), Two((C1 * Gx.x + S1 * Gx.y) * Size, (C1 * Gx.y - S1 * Gx.x) * Size), Two((C1 * Gy.x + S1 * Gy.y) * Size, (C1 * Gy.y - S1 * Gy.x) * Size));
				float4 M = LT_READ(Stone, Two((C2 * Uv.x + S2 * Uv.y) * Size2 + 0.371f, (C2 * Uv.y - S2 * Uv.x) * Size2 + 0.613f), Two((C2 * Gx.x + S2 * Gx.y) * Size2, (C2 * Gx.y - S2 * Gx.x) * Size2), Two((C2 * Gy.x + S2 * Gy.y) * Size2, (C2 * Gy.y - S2 * Gy.x) * Size2));
				L = L + (M + L * -1.0f) * saturate((M.w - L.w) * 3.0f + (M.z - L.z) * 2.0f + 0.5f);
			}

			// What is laid piece by piece (one plank or one block is a piece by itself): how long and how high a piece is, its bond,
			// its joint.
			float Laid = Brick + Slate + Tile + Board + Sett + Cut, Lapped = Slate + Tile;
			float High = 1.0f, Long = 1.0f, InCol = 0.0f, InRow = 0.0f, Tone = 0.0f, Odd = 0.0f, Told = 0.0f, Seam = 0.0f;
			if (Laid * Many > 0.5f)
			{
				High = 0.075f * Brick + 0.125f * Slate + 0.155f * Tile + 3.1f * Board + 0.115f * Sett + 40.0f * Cut;
				Long = 0.235f * Brick + 0.21f * Slate + 0.17f * Tile + 0.205f * Board + 0.15f * Sett + 0.92f * Cut;
				float Gap = 0.0055f * Brick + 0.0025f * Slate + 0.002f * Tile + 0.0045f * Board + 0.009f * Sett + 0.004f * Cut;
				// (boards stand side by side, each broken off at its own height; the others lie in rows, each row on its own from the last)
				float Rows = Uv.y / High, Cols = Uv.x / Long;
				float RowOf = floor(Rows);
				float Shift = 0.0f;
				if (Board < 0.5f)
				{
					Shift = 0.5f * RowOf + (0.30f * (Lot(RowOf, 7.0f) - 0.5f)) * (1.0f - 0.8f * Brick) + 0.37f * Cut * Lot(RowOf, 11.0f);
				}
				float ColOf = floor(Cols + Shift);
				InCol = Part(Cols + Shift);
				if (Board > 0.5f)
				{
					Rows = Rows + Lot(ColOf, 5.0f);
					RowOf = floor(Rows);
				}
				InRow = Part(Rows);
				Tone = Lot(ColOf, RowOf + 131.0f * Board);
				Odd = Lot(ColOf + 57.0f, RowOf + 23.0f);
				// (seen from so far that a piece is no wider than the pixel, all are one)
				Told = saturate(1.6f - 1.3f * max(Foot.x / Long, Foot.y / High));
				float Side = min(InCol, 1.0f - InCol) * Long, End = min(InRow, 1.0f - InRow) * High;
				Seam = max(Joint(Side, Gap, Foot.x), Joint(End, Gap, Foot.y) * (1.0f - (Lapped + Cut)));
			}

			// Daub at its size; straw and wood drawn out along the slope or the board.
			float2 Run = Two(0.3125f * (1.0f + 5.0f * Thatch + 4.6f * Board + 1.3f * Broken + 0.9f * (Slate + Tile + Cut)), 0.3125f * (1.0f - 0.68f * Thatch - 0.70f * Board + 1.3f * Broken + 0.9f * (Slate + Tile + Cut)));
			float4 D = LT_READ(Daub, Two(Uv.x * Run.x + 0.413f * Tone, Uv.y * Run.y + 0.287f * Tone), Two(Gx.x * Run.x, Gx.y * Run.y), Two(Gy.x * Run.x, Gy.y * Run.y));
			float Fine = D.z - 0.5f, Stoned = L.z - 0.5f;
			float Light = 0.30f * Own.x + 0.59f * Own.y + 0.11f * Own.z;

			// Its paint, kind by kind, each round the point's own; and its relief, along the face and up it.
			float Speak = How.z;
			float3 Paint = Own * (1.0f + Speak * (0.42f * Fine + 0.34f * Cloud));
			float Hand = 0.0f, Right = 0.0f, Up = 0.0f;
			if (Lime > 0.5f)
			{
				// The wash: rubbed, stained, and in places come away to the clay under it, a dark line round each hole's edge.
				float Goes = (0.10f + 0.95f * Cloud + 0.7f * Broad) * How.y;
				float Bare = saturate((D.w - 1.0f + Goes) * 18.0f), Rim = saturate((D.w - 0.965f + Goes) * 18.0f) * (1.0f - Bare);
				float3 Clay = float3(0.560f, 0.480f, 0.375f) * (clamp(Light * 1.55f, 0.10f, 1.10f) * (1.0f + 0.60f * Fine));
				Paint = Mixed(Paint * (1.0f - 0.20f * Rim), Clay, 0.88f * Bare);
				Hand = 0.30f + 0.20f * Bare;
			}
			if (Coat > 0.5f)
			{
				// Render: lime and sand floated on, harder than the wash. The rain runs down it in streaks, the frost lifts it in
				// chips, lighter at their broken edge and grey with old mortar within; it weathers in broad clouds.
				float Runs = Streaks * saturate(0.45f + 3.0f * Broad + 2.0f * Cloud);
				float Lifts = -0.055f + 0.55f * Cloud + 0.45f * Broad;
				float Chip = saturate((D.w - 1.0f + Lifts) * 18.0f), Lip = saturate((D.w - 0.975f + Lifts) * 18.0f) * (1.0f - Chip);
				float3 Coated = Own * (1.0f + Speak * (0.30f * Fine + 0.42f * Cloud + 0.34f * min(Runs, 0.06f)));
				Paint = Mixed(Coated * (1.0f + 0.10f * Lip), Mixed(Own, float3(0.47f, 0.44f, 0.39f) * (0.35f + 1.1f * Light), 0.75f) * (0.86f + 0.7f * Fine), 0.85f * Chip);
				Hand = 0.24f + 0.40f * Chip;
			}
			if (Stones > 0.5f)
			{
				// Stone: every one its own tone, a little warmer or greyer; the joints out of the light, lime in some, moss in the damp.
				float3 Tint = float3(1.0f + 0.16f * Stoned, 1.0f, 1.0f - 0.20f * Stoned);
				float Shade = 1.0f + Speak * ((0.95f - 0.40f * Block) * Stoned + 0.30f * Cloud);
				float3 Rock = float3(Own.x * Tint.x, Own.y * Tint.y, Own.z * Tint.z) * Shade;
				float Limed = saturate(0.35f + 2.4f * Broad + 0.55f * Block);
				float3 Between = Mixed(Own * (0.36f + 0.26f * Block), Own * (0.90f + 0.5f * Fine), (0.62f + 0.2f * Block) * Limed);
				float Mossy = saturate(2.2f * (Clouds.w - 0.62f) + 1.5f * (0.5f - L.w)) * saturate(0.5f + 2.0f * Broad);
				Rock = Mixed(Rock, float3(0.235f, 0.270f, 0.150f) * (0.8f + 0.6f * Fine + 0.3f * Light), 0.42f * Mossy);
				Paint = Mixed(Between, Rock, L.w);
				Right = (L.x * 2.0f - 1.0f) * 1.15f;
				Up = (L.y * 2.0f - 1.0f) * 1.15f;
			}
			if (Laid > 0.5f)
			{
				// What is laid piece by piece.
				float Spread = 0.30f * Brick + 0.30f * Slate + 0.34f * Tile + 0.24f * Board + 0.30f * Sett + 0.13f * Cut;
				float3 Piece = Own * (1.0f + Speak * (Spread * (Tone - 0.5f) * Told + (0.40f + 0.45f * Board + 0.25f * Cut) * Fine + 0.24f * Cloud));
				Piece.x = Piece.x * (1.0f + (0.10f * (Brick + Tile + Board) + 0.04f * (Slate + Sett)) * (Odd - 0.5f) * Told);
				Piece.z = Piece.z * (1.0f - (0.12f * (Brick + Tile + Board) - 0.05f * (Slate + Sett)) * (Odd - 0.5f) * Told);
				if (Lapped > 0.5f)
				{
					// (a slate or a tile overhangs the one under it: a line of shade below its edge; here and there one has slipped)
					float Under = saturate((InRow - 1.0f) * High / max(Foot.y, 0.006f) + 1.0f + 0.010f / max(Foot.y, 0.006f)) * saturate(0.03f / max(Foot.y, 0.006f));
					float Slipped = (Odd > 0.985f ? 1.0f : 0.0f) * Told;
					Piece = Piece * ((1.0f - 0.45f * Under) * (1.0f - 0.45f * Slipped));
				}
				// (lichen on an old roof and on cut stone, dirt in the setts)
				if (Lapped + Cut > 0.5f)
				{
					float Grown = saturate(5.0f * (Clouds.w - 0.70f) + 1.6f * Fine) * (0.40f * Lapped + 0.35f * Cut);
					Piece = Mixed(Piece, float3(0.50f, 0.50f, 0.40f) * (0.35f + 0.9f * Light), Grown);
				}
				float Fouled = saturate(Seam * (0.92f - 0.25f * Brick) + Sett * saturate(3.0f * Broad + 1.2f * Fine - 0.05f) * 0.7f);
				if (Fouled > 0.0f)
				{
					float3 Dirt = Mixed(Own * 0.42f, float3(0.33f, 0.28f, 0.21f), 0.55f * Sett);
					Dirt = Mixed(Dirt, Own * 1.12f, 0.42f * Brick);
					Piece = Mixed(Piece, Dirt, Fouled);
				}
				Paint = Piece;
				Hand = 0.55f;
				// (each piece sits a little its own way; a sett is round on top; a slate tips out at its foot)
				Right = Told * ((Odd - 0.5f) * (0.10f * Brick + 0.16f * Lapped + 0.18f * Board + 0.12f * Sett) + Sett * 1.5f * (InCol - 0.5f) * abs(InCol - 0.5f) * 2.0f);
				Up = Told * ((Tone - 0.5f) * (0.08f * Brick + 0.12f * Lapped + 0.10f * Sett) - 0.05f * Lapped + Sett * 1.5f * (InRow - 0.5f) * abs(InRow - 0.5f) * 2.0f);
			}
			if (Thatch > 0.5f)
			{
				// Thatch: straws, each its own, greyer and darker in strands.
				Paint = Own * (1.0f + Speak * (1.05f * Fine + 0.30f * Cloud));
				Hand = 0.9f;
			}
			if (Char > 0.5f)
			{
				// Char: cracked across and along into small blocks, their tops silvered here and there.
				float Silver = saturate(3.0f * Stoned + 2.0f * Cloud - 0.15f) * L.w;
				Paint = Mixed(Own * (0.45f + 0.62f * L.w + 0.8f * Stoned), float3(0.40f, 0.39f, 0.38f), 0.30f * Silver);
				Right = (L.x * 2.0f - 1.0f) * 0.8f;
				Up = (L.y * 2.0f - 1.0f) * 0.8f;
			}
			if (Sack > 0.5f)
			{
				// Sacking: its weave, seen close by, earth rubbed into it.
				float Woof = saturate(1.4f - 360.0f * max(Foot.x, Foot.y)), Weave = 0.0f;
				if (Woof > 0.0f)
				{
					Weave = sin(Uv.x * 785.0f) * sin(Uv.y * 785.0f) * Woof;
				}
				Paint = Own * (1.0f + Speak * (0.55f * Fine + 0.40f * Cloud + 0.10f * Weave));
				Hand = 0.8f;
			}
			if (Wattle > 0.5f)
			{
				// Wattle: each rod its own tone, round, dark where the next one lies on it, and now before a stake, now behind it.
				float Rod = Uv.y / 0.071f, RodOf = floor(Rod), InRod = 2.0f * Part(Rod) - 1.0f, Bay = Uv.x / 0.514f;
				float Weft = sin(3.14159265f * (Bay + RodOf)), Clear = saturate(1.35f - 16.0f * Foot.y);
				Paint = Own * (1.0f + Speak * (0.45f * Fine + 0.30f * Cloud + Clear * (0.52f * (Lot(RodOf, 41.0f) - 0.5f) + 0.17f - 0.62f * InRod * InRod + 0.20f * Weft)));
				Right = Clear * 0.35f * cos(3.14159265f * (Bay + RodOf));
				Up = Clear * 0.9f * InRod;
			}
			if (Broken > 0.5f)
			{
				// Broken stuff: stones of three sizes thrown down one over the other, dust and crumbs between them; each tipped its own
				// way, light on its broken edge, dark under it. (Seen from so far that they are no wider than the pixel: their mean.)
				float Px = max(max(Foot.x, Foot.y), 0.0015f), Wander = 0.55f * Cloud;
				// (lime and dust have run down between them in places, and lie over the small ones there)
				float Drift = saturate(0.42f + 5.0f * (LT_READ_LOD(Daub, Two(Uv.x * 0.31f + 0.71f, Uv.y * 0.29f + 0.13f), 1.5f).z - 0.5f) + 1.6f * Fine + Loose);
				float3 Heap = Own * (0.70f + 0.28f * Drift + 0.80f * Fine + 0.30f * Cloud);
				float2 Tip = Two(0.0f, 0.0f);
				// (each size only where one of its stones is wider than a third of the pixel or so: past that its own fade has it at nought)
				float Seen = saturate(1.5f - 24.0f * Px) * (1.0f - 0.80f * Drift), On = 0.0f;
				if (Seen > 0.0f)
				{
					LandWallStone S = Stone1(Two(0.921f * Uv.x + 0.389f * Uv.y + Wander, 0.921f * Uv.y - 0.389f * Uv.x), 0.062f, 0.86f, 3.0f);
					On = saturate(S.In / Px + 0.5f) * Seen;
					Heap = Heap * (1.0f - 0.34f * Seen * Beside(S, 0.011f));
					Heap = Mixed(Heap, Own * (0.72f + 0.34f * S.Tone + 0.5f * Fine), On);
					Tip = Two(On * (0.9f * (S.Tone - 0.5f) + 0.75f * S.To.x * saturate(1.0f - S.In * 140.0f)), On * (0.9f * (S.Odd - 0.5f) + 0.75f * S.To.y * saturate(1.0f - S.In * 140.0f)));
				}
				Seen = saturate(1.5f - 9.5f * Px);
				if (Seen > 0.0f)
				{
					LandWallStone S = Stone1(Two(0.342f * Uv.x - 0.940f * Uv.y, 0.342f * Uv.y + 0.940f * Uv.x + Wander), 0.155f - 0.065f * Loose, 0.66f - 0.58f * Loose, 9.0f);
					On = saturate(S.In / Px + 0.5f) * Seen;
					Heap = Heap * (1.0f - (0.58f - 0.30f * Drift) * Seen * Beside(S, 0.022f));
					float3 One = Own * (0.72f + 0.42f * S.Tone + 0.55f * Fine);
					One = Mixed(One, float3(One.x * 1.05f, One.y, One.z * 0.92f), S.Odd);
					// (here and there a flake of its wash or its lime, and one burnt dark)
					One = One * (S.Odd > 0.90f ? 1.24f : S.Odd < 0.07f ? 0.58f : 1.0f);
					Heap = Mixed(Heap, One, On);
					Tip = Two(lerp(Tip.x, 1.0f * (S.Tone - 0.5f) + 0.85f * S.To.x * saturate(1.0f - S.In * 70.0f), On), lerp(Tip.y, 1.0f * (S.Odd - 0.5f) + 0.85f * S.To.y * saturate(1.0f - S.In * 70.0f), On));
				}
				// (turned back as they were turned: the second size's way, near enough the first's and the third's for a tilt that is chance)
				Right = 0.342f * Tip.x + 0.940f * Tip.y;
				Up = 0.342f * Tip.y - 0.940f * Tip.x;
				Seen = saturate(1.5f - 4.0f * Px);
				if (Seen > 0.0f)
				{
					LandWallStone S = Stone1(Two(0.788f * Uv.x + 0.616f * Uv.y, 0.788f * Uv.y - 0.616f * Uv.x + Wander), 0.36f - 0.20f * Loose, 0.31f - 0.28f * Loose, 21.0f);
					On = saturate(S.In / Px + 0.5f) * Seen;
					Heap = Heap * (1.0f - (0.72f - 0.25f * Drift) * Seen * Beside(S, 0.045f));
					float3 One = Own * (0.80f + 0.32f * S.Tone + 0.62f * Fine + 0.4f * Stoned);
					One = Mixed(One, float3(One.x * 0.97f, One.y, One.z * 1.04f), S.Odd);
					Heap = Mixed(Heap, One, On);
					float Tx = 0.75f * (S.Tone - 0.5f) + 0.9f * S.To.x * saturate(1.0f - S.In * 42.0f), Ty = 0.75f * (S.Odd - 0.5f) + 0.9f * S.To.y * saturate(1.0f - S.In * 42.0f);
					Right = lerp(Right, 0.788f * Tx - 0.616f * Ty, On);
					Up = lerp(Up, 0.788f * Ty + 0.616f * Tx, On);
				}
				if (Speak > 0.0f)
				{
					Paint = Heap;
				}
				Hand = 0.8f;
			}
			Paint = float3(saturate(Paint.x), saturate(Paint.y), saturate(Paint.z));

			Right = Right + (D.x * 2.0f - 1.0f) * Hand * (1.0f + 0.8f * (Thatch + Board));
			Up = Up + (D.y * 2.0f - 1.0f) * Hand * (1.0f - 0.7f * (Thatch + Board));
			if (Across > 0.5f)
			{
				float Was = Right;
				Right = Up;
				Up = Was;
			}

			Out.Paint = Mixed(Own, Paint, Said);
			float By = How.x * Said;
			if (Flat > 0.5f)
			{
				Out.Lean = float3(Right, Up, 0.0f) * By;
			}
			else
			{
				// (up a slope: toward the wall's back as it rises)
				float Back = clamp(Facing.z, -0.94f, 0.94f), Hold = 1.0f / Level;
				Out.Lean = float3(Way.x * Right - Facing.x * Hold * Back * Up, Way.y * Right - Facing.y * Hold * Back * Up, Up * sqrt(max(1.0f - Back * Back, 0.0f))) * By;
			}
			Out.Rough = lerp(1.0f, 1.0f - 0.34f * Slate - 0.10f * Tile - 0.10f * Cut, Said);
		}
		if (How.w > 0.0f)
		{
			// Rain on it: what lies open to the sky soaked through, a wall in streaks and broad stains with drier places between;
			// what drinks water darkens and its colour deepens, and a film of it shines on slates, tiles and cut stone.
			float Soaked = How.w * lerp(saturate(0.62f + 1.3f * Streaks + 3.2f * Broad + 1.9f * Cloud), 1.0f, saturate(2.5f * Facing.z));
			float Drinks = 0.24f - 0.07f * (Slate + Tile + Cut) * Said;
			float Grey = 0.30f * Out.Paint.x + 0.59f * Out.Paint.y + 0.11f * Out.Paint.z, Deeper = 1.0f + 0.22f * Soaked, Darker = 1.0f - Drinks * Soaked;
			Out.Paint = float3(max(Grey + (Out.Paint.x - Grey) * Deeper, 0.0f) * Darker, max(Grey + (Out.Paint.y - Grey) * Deeper, 0.0f) * Darker, max(Grey + (Out.Paint.z - Grey) * Deeper, 0.0f) * Darker);
			Out.Rough = Out.Rough * (1.0f - (0.25f + 0.25f * (Slate + Tile + Cut) * Said) * Soaked);
		}
		return Out;
	}
};
