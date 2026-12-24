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
// It says what paint lies there (Paint, in the vertex colours' own numbers), how the face leans (Lean, added to the mesh's
// facing: the field's east, north and up) and how dull it is (Rough, times the ink's own).
// The pictures are Tools/land_look/make_wall_textures.py's: T_LandStone (Stone) and T_LandDaub (Daub).
struct LandWallLook
{
	float3 Paint;
	float3 Lean;
	float Rough;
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

	// At: the place in metres, east, north and up; Facing: the mesh's own; Ax, Ay: how At changes over the picture's pixel;
	// Own: the point's paint. How: how strong the relief is, how much of the wash is gone, how far stone from stone in tone, 0.
	LandWallLook Look(float3 At, float3 Facing, float3 Ax, float3 Ay, float Code, float3 Own, float4 How, LT_TEXTURE(Stone), LT_TEXTURE(Daub))
	{
		float What = floor(Code * 31.875f), Said = Code > 0.99f ? 0.0f : 1.0f;
		float Lime = Is(What, 0.0f), Field = Is(What, 1.0f), Block = Is(What, 2.0f), Brick = Is(What, 3.0f), Slate = Is(What, 4.0f), Tile = Is(What, 5.0f);
		float Thatch = Is(What, 6.0f), Wood = Is(What, 12.0f), Hewn = Is(What, 14.0f), Board = Is(What, 7.0f) + Wood, Char = Is(What, 8.0f), Broken = Is(What, 9.0f), Sett = Is(What, 10.0f), Cut = Is(What, 11.0f) + Hewn, Sack = Is(What, 13.0f);
		// (one plank or one block: its grain and no joints)
		float Many = 1.0f - Wood - Hewn;
		// (snow lies on it: nothing of it shows)
		Said = Said * (1.0f - saturate((0.30f * Own.x + 0.59f * Own.y + 0.11f * Own.z - 0.76f) * 10.0f) * saturate((Facing.z - 0.2f) * 5.0f));

		// Along the wall and up it. What lies flat is read by the field's own east and north (a heap's slopes too).
		float Level = sqrt(max(Facing.x * Facing.x + Facing.y * Facing.y, 0.000001f)), Flat = Level < 0.35f + 0.45f * Broken + 0.35f * (Sack + Wood) ? 1.0f : 0.0f;
		float2 Way = Along(-Facing.y, Facing.x);
		// (a slope's length for its height, where it is one plane; on what is round that would draw the picture out in rings)
		float Steep = Level > 0.955f || Broken + Sack + Wood + Char > 0.5f ? 1.0f : 1.0f / max(Level, 0.35f);
		float2 Uv = Two(lerp(At.x * Way.x + At.y * Way.y, At.x, Flat), lerp(At.z * Steep, At.y, Flat));
		float2 Gx = Two(lerp(Ax.x * Way.x + Ax.y * Way.y, Ax.x, Flat), lerp(Ax.z * Steep, Ax.y, Flat));
		float2 Gy = Two(lerp(Ay.x * Way.x + Ay.y * Way.y, Ay.x, Flat), lerp(Ay.z * Steep, Ay.y, Flat));
		float2 Foot = Two(abs(Gx.x) + abs(Gy.x), abs(Gx.y) + abs(Gy.y));

		// The pictures. Stones: at their size; squared blocks larger, char's cracks far smaller, broken stuff its own way. Two
		// places of the one picture, changing over along a wandering line, or it would come round every 2.4 m.
		float Size = 0.41667f * (1.0f + Block * -0.32f + Char * 5.5f + Broken * 0.9f);
		float4 Clouds = LT_READ_LOD(Daub, Two(Uv.x * 0.043f + 0.31f, Uv.y * 0.061f), 3.0f), Wide = LT_READ_LOD(Daub, Two(Uv.x * 0.0117f, Uv.y * 0.0171f + 0.47f), 4.0f);
		float Cloud = Clouds.z - 0.5f, Broad = Wide.z - 0.5f;
		float2 S = Two(Uv.x * Size, Uv.y * Size), Sx = Two(Gx.x * Size, Gx.y * Size), Sy = Two(Gy.x * Size, Gy.y * Size);
		float Over = saturate(Cloud * 30.0f + 0.5f);
		// (of broken stuff the second is turned a quarter round: no courses in a heap)
		float2 S2 = Two(lerp(S.x, -S.y, Broken) + 0.371f, lerp(S.y, S.x, Broken) + 0.613f), S2x = Two(lerp(Sx.x, -Sx.y, Broken), lerp(Sx.y, Sx.x, Broken)), S2y = Two(lerp(Sy.x, -Sy.y, Broken), lerp(Sy.y, Sy.x, Broken));
		float4 L = LT_READ(Stone, S, Sx, Sy), M = LT_READ(Stone, S2, S2x, S2y);
		Over = lerp(Over, 0.5f, Broken);
		L = L + (M + L * -1.0f) * Over;
		// Daub at its size; straw and wood drawn out along the slope or the board.
		float2 Run = Two(0.3125f * (1.0f + 5.0f * Thatch + 4.6f * Board + 1.3f * Broken + 0.9f * (Slate + Tile + Cut)), 0.3125f * (1.0f - 0.68f * Thatch - 0.70f * Board + 1.3f * Broken + 0.9f * (Slate + Tile + Cut)));

		// What is laid piece by piece: how long and how high a piece is, its bond, its joint.
		float High = 0.075f * Brick + 0.125f * Slate + 0.155f * Tile + 3.1f * Board + 0.115f * Sett + 40.0f * Cut + (Lime + Field + Block + Thatch + Char + Broken + Sack);
		float Long = 0.235f * Brick + 0.21f * Slate + 0.17f * Tile + 0.205f * Board + 0.15f * Sett + 0.92f * Cut + (Lime + Field + Block + Thatch + Char + Broken + Sack);
		float Gap = 0.0055f * Brick + 0.0025f * Slate + 0.002f * Tile + 0.0045f * Board + 0.009f * Sett + 0.004f * Cut;
		float Laid = Brick + Slate + Tile + Board + Sett + Cut;
		// (boards stand side by side, each broken off at its own height; the others lie in rows, each row on its own from the last)
		float Rows = Uv.y / High, Cols = Uv.x / Long;
		float RowOf = floor(Rows);
		float Shift = 0.5f * RowOf + (0.30f * (Lot(RowOf, 7.0f) - 0.5f)) * (1.0f - 0.8f * Brick) + 0.37f * Cut * Lot(RowOf, 11.0f);
		float ColOf = floor(Cols + Shift * (1.0f - Board));
		float InCol = Part(Cols + Shift * (1.0f - Board));
		Rows = Rows + Board * Lot(ColOf, 5.0f);
		RowOf = floor(Rows);
		float InRow = Part(Rows);
		float Side = min(InCol, 1.0f - InCol) * Long, End = min(InRow, 1.0f - InRow) * High;
		float Tone = Lot(ColOf, RowOf + 131.0f * Board), Odd = Lot(ColOf + 57.0f, RowOf + 23.0f);
		// (seen from so far that a piece is no wider than the pixel, all are one)
		float Told = saturate(1.6f - 1.3f * max(Foot.x / Long, Foot.y / High)) * Laid * Many;

		float4 D = LT_READ(Daub, Two(Uv.x * Run.x + 0.413f * Tone * Laid * Many, Uv.y * Run.y + 0.287f * Tone * Laid * Many), Two(Gx.x * Run.x, Gx.y * Run.y), Two(Gy.x * Run.x, Gy.y * Run.y));
		float Fine = D.z - 0.5f, Stoned = L.z - 0.5f;
		float Light = 0.30f * Own.x + 0.59f * Own.y + 0.11f * Own.z;

		// Its paint, kind by kind, each round the point's own.
		float Speak = How.z;
		// The wash: rubbed, stained, and in places come away to the clay under it, a dark line round each hole's edge.
		float Goes = (0.10f + 0.95f * Cloud + 0.7f * Broad) * How.y;
		float Bare = saturate((D.w - 1.0f + Goes) * 18.0f) * Lime, Rim = saturate((D.w - 0.965f + Goes) * 18.0f) * Lime * (1.0f - Bare);
		float3 Clay = float3(0.560f, 0.480f, 0.375f) * (clamp(Light * 1.55f, 0.10f, 1.10f) * (1.0f + 0.60f * Fine));
		float3 Washed = Own * (1.0f + Speak * (0.42f * Fine + 0.34f * Cloud));
		float3 Paint = Mixed(Washed * (1.0f - 0.20f * Rim), Clay, 0.88f * Bare);
		// Stone: every one its own tone, a little warmer or greyer; the joints out of the light, lime in some, moss in the damp.
		float Stones = Field + Block;
		float3 Tint = float3(1.0f + 0.16f * Stoned, 1.0f, 1.0f - 0.20f * Stoned);
		float Shade = 1.0f + Speak * ((0.95f - 0.40f * Block) * Stoned + 0.30f * Cloud);
		float3 Rock = float3(Own.x * Tint.x, Own.y * Tint.y, Own.z * Tint.z) * Shade;
		float Limed = saturate(0.35f + 2.4f * Broad + 0.55f * Block);
		float3 Between = Mixed(Own * (0.36f + 0.26f * Block), Own * (0.90f + 0.5f * Fine), (0.62f + 0.2f * Block) * Limed);
		float Mossy = saturate(2.2f * (Clouds.w - 0.62f) + 1.5f * (0.5f - L.w)) * saturate(0.5f + 2.0f * Broad);
		Rock = Mixed(Rock, float3(0.235f, 0.270f, 0.150f) * (0.8f + 0.6f * Fine + 0.3f * Light), 0.42f * Mossy);
		Paint = Mixed(Paint, Mixed(Between, Rock, L.w), Stones);
		// What is laid piece by piece.
		float Seam = max(Joint(Side, Gap, Foot.x), Joint(End, Gap, Foot.y) * (1.0f - (Slate + Tile + Cut))) * Laid * Many;
		float Spread = 0.30f * Brick + 0.30f * Slate + 0.34f * Tile + 0.24f * Board + 0.30f * Sett + 0.13f * Cut;
		float3 Piece = Own * (1.0f + Speak * (Spread * (Tone - 0.5f) * Told + (0.40f + 0.45f * Board + 0.25f * Cut) * Fine + 0.24f * Cloud));
		Piece.x = Piece.x * (1.0f + (0.10f * (Brick + Tile + Board) + 0.04f * (Slate + Sett)) * (Odd - 0.5f) * Told);
		Piece.z = Piece.z * (1.0f - (0.12f * (Brick + Tile + Board) - 0.05f * (Slate + Sett)) * (Odd - 0.5f) * Told);
		// (a slate or a tile overhangs the one under it: a line of shade below its edge; here and there one has slipped)
		float Lapped = Slate + Tile;
		float Under = saturate((InRow - 1.0f) * High / max(Foot.y, 0.006f) + 1.0f + 0.010f / max(Foot.y, 0.006f)) * saturate(0.03f / max(Foot.y, 0.006f)) * Lapped;
		float Slipped = (Odd > 0.985f ? 1.0f : 0.0f) * Lapped * Told;
		Piece = Piece * ((1.0f - 0.45f * Under) * (1.0f - 0.45f * Slipped));
		// (lichen on an old roof and on cut stone, dirt in the setts)
		float Grown = saturate(5.0f * (Clouds.w - 0.70f) + 1.6f * Fine) * (0.40f * Lapped + 0.35f * Cut);
		Piece = Mixed(Piece, float3(0.50f, 0.50f, 0.40f) * (0.35f + 0.9f * Light), Grown);
		float3 Dirt = Mixed(Own * 0.42f, float3(0.33f, 0.28f, 0.21f), 0.55f * Sett);
		Dirt = Mixed(Dirt, Own * 1.12f, 0.42f * Brick);
		Piece = Mixed(Piece, Dirt, saturate(Seam * (0.92f - 0.25f * Brick) + Sett * saturate(3.0f * Broad + 1.2f * Fine - 0.05f) * 0.7f));
		Paint = Mixed(Paint, Piece, Laid);
		// Thatch: straws, each its own, greyer and darker in strands.
		Paint = Mixed(Paint, Own * (1.0f + Speak * (1.05f * Fine + 0.30f * Cloud)), Thatch);
		// Char: cracked across and along into small blocks, their tops silvered here and there.
		float Silver = saturate(3.0f * Stoned + 2.0f * Cloud - 0.15f) * L.w;
		Paint = Mixed(Paint, Mixed(Own * (0.45f + 0.62f * L.w + 0.8f * Stoned), float3(0.40f, 0.39f, 0.38f), 0.30f * Silver), Char);
		// Sacking: its weave, seen close by, earth rubbed into it.
		float Weave = sin(Uv.x * 785.0f) * sin(Uv.y * 785.0f) * saturate(1.4f - 360.0f * max(Foot.x, Foot.y));
		Paint = Mixed(Paint, Own * (1.0f + Speak * (0.55f * Fine + 0.40f * Cloud + 0.10f * Weave)), Sack);
		// Broken stuff: lumps and dust.
		Paint = Mixed(Paint, Own * (1.0f + Speak * (0.85f * Fine + 0.95f * Stoned)) * (0.72f + 0.28f * L.w), Broken);
		Paint = float3(saturate(Paint.x), saturate(Paint.y), saturate(Paint.z));

		// The relief: along the face and up it.
		float Up = (L.y * 2.0f - 1.0f) * (1.15f * Stones + 0.8f * Char + 1.2f * Broken), Right = (L.x * 2.0f - 1.0f) * (1.15f * Stones + 0.8f * Char + 1.2f * Broken);
		float Hand = Lime * (0.50f + 0.10f * Bare) + 0.55f * Laid + 0.9f * Thatch + 1.3f * Broken + 0.8f * Sack;
		Right = Right + (D.x * 2.0f - 1.0f) * Hand * (1.0f + 0.8f * (Thatch + Board));
		Up = Up + (D.y * 2.0f - 1.0f) * Hand * (1.0f - 0.7f * (Thatch + Board));
		// (each piece sits a little its own way; a sett is round on top; a slate tips out at its foot)
		Right = Right + Told * ((Odd - 0.5f) * (0.10f * Brick + 0.16f * Lapped + 0.18f * Board + 0.12f * Sett) + Sett * 1.5f * (InCol - 0.5f) * abs(InCol - 0.5f) * 2.0f);
		Up = Up + Told * ((Tone - 0.5f) * (0.08f * Brick + 0.12f * Lapped + 0.10f * Sett) - 0.05f * Lapped + Sett * 1.5f * (InRow - 0.5f) * abs(InRow - 0.5f) * 2.0f);

		LandWallLook Out;
		Out.Paint = Mixed(Own, Paint, Said);
		float By = How.x * Said, Rises = lerp(1.0f, 0.0f, Flat);
		// (up a slope: toward the wall's back as it rises)
		float Back = Flat > 0.5f ? 0.0f : clamp(Facing.z, -0.94f, 0.94f), Hold = 1.0f / Level;
		Out.Lean = float3(lerp(Way.x * Right - Facing.x * Hold * Back * Up, Right, Flat), lerp(Way.y * Right - Facing.y * Hold * Back * Up, Up, Flat), Up * Rises * sqrt(max(1.0f - Back * Back, 0.0f))) * By;
		Out.Rough = lerp(1.0f, 1.0f - 0.34f * Slate - 0.10f * Tile - 0.10f * Cut, Said);
		return Out;
	}
};
