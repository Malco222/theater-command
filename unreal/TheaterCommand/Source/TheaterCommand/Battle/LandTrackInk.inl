// A VEHICLE'S MARKS ON THE CHIP (release 2, the row "trackprints"; Brian, 24 December 2026: "Make it look great"): the one
// text that M_LandTracks' Custom node holds (Tools/build_content.py, build_land_surface with tracks) and that the cloud's
// painter (Tools/land_field/land_field_picture.cpp) compiles as C++ through Tools/fleet_sea/chip.h's stand-ins, so that the
// marks seen in the cloud's pictures are the marks the Mac draws. The common part of C++ and HLSL only: float to float4 by
// name (.x, no .xyz), plain functions, no loops. Pictures are read through LT_READ and LT_READ_LOD, which each side defines.
//
// A mark is a strip laid over the ground (Battle/LandCrater, Ruts), wider than the track that made it. Its points carry the
// ground's own paint, and where on the mark they lie:
//   Uv     x: across, in half widths of the track (or tyre) from its middle, right of the way she drove above 0;
//          y: along, in links of the track, counted on from strip to strip (round again each Wrap links). In a print torn by
//          a tank that turned on the spot: -1 to 1 from its one end to its other
//   Code   the mesh's alpha: (8 x what + 4) / 255, what = the ground (0 grass, 1 corn or stubble, 2 earth, 3 snow) + 4 x the
//          print (0 a plate with one bar, 1 a waffle, 2 chevrons, 3 a tyre's lugs, 4 none: the stalks laid flat between her
//          tracks, 5 none: earth churned where she turned); 24 + the print: sand, gravel or bare stone; 28 + the print: a
//          street's setts under snow. 1: no mark, the paint as it is
// This text says what paint lies there (Paint, in the vertex colours' own numbers), how the ground leans (Lean, added to the
// mesh's own facing: the field's east and north), and whether there is a mark at all (Keep: below KeepLeast the strip is cut
// away, so that the ground, or an older track, shows). The ground's own grain and lie are laid over it afterwards, as over
// any ground: torn earth takes the soil's, pressed grass the sward's.
// The pictures are Tools/land_look/make_track_textures.py's: T_LandTracks (Prints) and T_LandTorn (Torn).
struct LandTrackLook
{
	float3 Paint;
	float2 Lean;
	float Keep;
};

struct LandTrackFns
{
	float2 Two(float X, float Y) { return float2(X, Y); }
	float Ease(float A, float B, float X)
	{
		float T = saturate((X - A) / (B - A));
		return T * T * (3.0f - 2.0f * T);
	}
	float3 Mixed(float3 A, float3 B, float T) { return A + (B - A) * T; }

	// (which way she drove there, east and north: how the ground's place changes along the strip)
	float2 Way(float2 Gx, float2 Gy, float2 Ax, float2 Ay)
	{
		float2 W = Ay * Gx.x - Ax * Gy.x;
		float Turn = Gx.x * Gy.y - Gy.x * Gx.y < 0.0f ? -1.0f : 1.0f;
		float Long = sqrt(max(W.x * W.x + W.y * W.y, 0.0000000001f));
		return W * (Turn / Long);
	}

	// At: the place in metres, east and north; Gx, Gy, Ax, Ay: how Uv and At change over the picture's pixel. How: how strong
	// the relief is, how much soil shows, how dark the damp earth is, how dry the country's earth lies (LandScape::DryEarth; 1: a
	// southern summer's, baked pale; 0: a green country's, damp under its skin).
	LandTrackLook Look(float2 Uv, float2 Gx, float2 Gy, float2 At, float2 Ax, float2 Ay, float Code, float3 Ground, float4 How, LT_TEXTURE(Prints), LT_TEXTURE(Torn))
	{
		float What = floor(Code * 31.875f), Setts = What > 27.5f ? 1.0f : 0.0f, Sand = What > 23.5f ? 1.0f - Setts : 0.0f;
		float Print = What > 23.5f ? What - 24.0f - 4.0f * Setts : floor(What * 0.25f), On = What > 23.5f ? 2.0f + Setts : What - 4.0f * Print;
		// (snow lies thick where the ground's own paint is white; where it is thin or gone her tracks go through it into the
		// grass and the earth, the one running into the other. Told strip by strip, a mark went brown, white, brown)
		float Lying = On > 2.5f ? 1.0f : 0.0f;
		// (on a street only the snow takes her mark, as thick as hides the setts: LandRowsChip's Paved. Bare stones keep none)
		float Thick = saturate(5.0f * (0.30f * Ground.x + 0.59f * Ground.y + 0.11f * Ground.z - 0.62f));
		float Grass = On < 0.5f ? 1.0f : 0.5f * Lying, Corn = abs(On - 1.0f) < 0.5f ? 1.0f : 0.0f;
		float Wheel = abs(Print - 3.0f) < 0.5f ? 1.0f : 0.0f, Mat = abs(Print - 4.0f) < 0.5f ? 1.0f : 0.0f, Churned = Print > 4.5f ? 1.0f : 0.0f, Printed = 1.0f - max(Mat, Churned);

		// The pictures. Torn earth lies by the field's own metres, turned, so that no two tracks are torn alike; the pressed
		// stalks and the print run with the track.
		float2 P = Two(At.x * 0.5119f + At.y * 0.3588f, At.y * 0.5119f - At.x * 0.3588f);
		float2 Px = Two(Ax.x * 0.5119f + Ax.y * 0.3588f, Ax.y * 0.5119f - Ax.x * 0.3588f), Py = Two(Ay.x * 0.5119f + Ay.y * 0.3588f, Ay.y * 0.5119f - Ay.x * 0.3588f);
		float4 T = LT_READ(Torn, P, Px, Py);
		float Broad = LT_READ_LOD(Torn, P * 0.131f, 4.0f).z - 0.5f, Fine = T.z - 0.5f;
		// (thin snow gives way under her here and holds there: told by its mean alone, a track over it was a ladder of bare earth
		// from end to end)
		float Snow = max(Lying * Ease(0.40f, 0.62f, (Ground.x + Ground.y + Ground.z) * 0.3333f + 0.55f * Broad + 0.22f * Fine), Setts);
		// (a churned print has no links to count: its stalks and its print are read as they come, and not used)
		float2 Run = Two(0.17f + 0.10f * Mat, 0.08333333f);
		float4 L = LT_READ(Torn, Two(Uv.x * Run.x + 0.37f * Print, Uv.y * Run.y), Two(Gx.x * Run.x, Gx.y * Run.y), Two(Gy.x * Run.x, Gy.y * Run.y));
		float Column = min(Print, 3.0f);
		float4 M = LT_READ(Prints, Two((Column + 0.5f + 0.43860f * clamp(Uv.x, -1.1f, 1.1f)) * 0.25f, Uv.y * 0.0625f), Two(Gx.x * 0.10965f, Gx.y * 0.0625f), Two(Gy.x * 0.10965f, Gy.y * 0.0625f));

		// How far from the track's middle: 1 at its edge. Ragged, by the clods; a churned print is a blunt oval that has run out
		// before its strip's four edges (they stood on the snow as straight cuts: 25 December).
		float A = abs(Uv.x);
		float2 Oval = Two(A * 0.4348f, abs(Uv.y));
		float Round = sqrt(sqrt(Oval.x * Oval.x * Oval.x * Oval.x + Oval.y * Oval.y * Oval.y * Oval.y));
		float From = lerp(A, 0.2f + 1.6f * Round, Churned);
		float Floor = 1.0f - Ease(0.93f, 1.04f, From + 0.20f * Fine + 0.10f * Broad);
		// (what she threw up beside it: a rough lip close by, single clods farther off)
		float Off = From + 0.55f * Broad - 0.75f * Fine;
		float Lip = (1.0f - Floor) * (1.0f - Ease(1.12f, 1.62f, Off));
		float Crumbs = (1.0f - Floor) * Ease(0.17f, 0.25f, Fine - 0.20f * (From - 1.0f) + 0.25f * Broad) * (1.0f - Ease(1.8f, 2.3f, From));
		float Beside = max(Lip, Crumbs) * (1.0f - 0.75f * Mat) * (1.0f - Churned * Ease(0.80f, 0.97f, Round));

		// The paints. Soil: this field's own, dark and damp where it is freshly turned, its clods' tops drying. Sand, gravel
		// and stone hold no damp: torn, they are the same pale ground a little deeper in tone, their print half run in.
		float3 Loam = Mixed(Ground, float3(0.350f, 0.290f, 0.215f), 0.78f - 0.16f * (1.0f - Grass));
		float3 Soil = Loam * ((1.0f - 0.10f * How.z) * (0.96f + 0.40f * Fine));
		// (and where no rain has fallen for weeks the earth is as pale under the skin as on it: her tracks grind its crust to dust,
		// a little deeper in tone where they pressed. A damp field's loam lay over a Roman summer as black-brown bands)
		float Dry = saturate(How.w) * (1.0f - Lying) * (1.0f - Sand);
		Soil = Mixed(Soil, Mixed(Ground, float3(0.60f, 0.51f, 0.39f), 0.10f + 0.40f * Grass) * (0.93f + 0.32f * Fine), Dry);
		Soil = Mixed(Soil, Ground * (0.88f + 0.30f * Fine), Sand);
		// (grass laid flat shows its pale undersides in streaks; straw its shine)
		float Streak = L.w - 0.5f;
		float3 Pressed = Mixed(Ground, float3(0.47f, 0.45f, 0.26f), 0.30f) * (0.90f + 0.42f * Streak);
		float3 Straw = Mixed(Ground, float3(0.66f, 0.56f, 0.36f), 0.62f) * (0.88f + 0.55f * Streak);
		float3 Packed = Mixed(Ground, float3(0.68f, 0.72f, 0.79f), 0.60f) * (0.97f + 0.10f * Fine);

		// The floor under her track. How much of what grew there is torn through: where the bars bit, and in bad places all.
		float Bite = 0.80f - M.z;
		float Bare = saturate((0.16f - 0.14f * Wheel + 1.35f * Bite * Printed + 1.25f * Broad + 0.60f * Fine - 0.45f * Streak) * How.y + Churned);
		float3 Under = Mixed(Pressed, Straw, Corn);
		Under = Mixed(Soil, Under, max(Grass, Corn) * (1.0f - Bare));
		// (snow: packed blue-grey, dirty where the bars went through to the ground)
		float Through = saturate((1.4f * Bite * Printed + 0.9f * Broad + 0.5f * Fine - 0.52f) * 2.2f * How.y + 0.55f * Churned);
		Under = Mixed(Under, Mixed(Packed, float3(0.36f, 0.31f, 0.26f), 0.85f * Through), Snow);
		// (the print itself: squeezed ridges drier, slots wet and out of the sky's light)
		float Open = lerp(1.0f, (0.64f + 0.40f * M.w) * (0.88f + 0.18f * M.z), Printed);
		Under = Under * lerp(1.0f, Open, How.x * (1.0f - 0.5f * max(Sand, 0.8f * Dry)));
		// (between the tracks the stalks lie flat and the earth shows between them)
		Under = Mixed(Under, Mixed(Soil * 0.95f, Straw, saturate(0.62f + 1.9f * Streak - 0.6f * Broad)), Mat * Corn);

		// Beside it: turf rolled up, its roots and its soil; snow heaped white; in corn, straw kicked aside.
		float Rooted = saturate(0.55f + 1.6f * Fine + 0.9f * Broad + 0.35f * Churned);
		float3 Heap = Mixed(Ground * (0.84f + 0.42f * Fine), Soil * 1.10f, Grass * Rooted + (1.0f - Grass) * 0.70f);
		Heap = Mixed(Heap, Straw * (0.94f + 0.4f * Fine), Corn * 0.80f);
		// (what she heaps is snow, also where the straw between makes the ground's mean colour yellow)
		Heap = Mixed(Heap, Mixed(Ground, float3(0.78f, 0.80f, 0.85f), 0.65f * Lying) * (1.0f + 0.22f * Fine), Snow * 0.92f);

		LandTrackLook Out;
		float None = Code > 0.99f ? 1.0f : 0.0f;
		Out.Paint = Mixed(Mixed(Mixed(Ground, Heap, Beside), Under, Floor), Ground, None);
		Out.Keep = max(max(Floor, Beside) * (1.0f - Setts * (1.0f - Ease(0.30f, 0.46f, Thick + 0.45f * Fine + 0.35f * Broad))), None);

		// The relief: the print's own lean, the clods' round it, and the lip's two sides, up from the floor and down to the grass.
		float2 Went = Way(Gx, Gy, Ax, Ay);
		float Right = (M.x * 2.0f - 1.0f) * 1.15f * Printed * Floor, Ahead = (M.y * 2.0f - 1.0f) * 1.15f * Printed * Floor;
		float Side = Uv.x < 0.0f ? -1.0f : 1.0f;
		float Slope = (Ease(1.16f, 1.6f, From) * (1.0f - Ease(1.6f, 2.1f, From)) - Ease(0.86f, 0.98f, From) * (1.0f - Ease(0.98f, 1.16f, From))) * (1.0f - Mat);
		Right = Right + Side * Slope * (0.55f + 0.35f * Snow) * (1.0f + 1.2f * Broad);
		float Rough = 1.25f * max(Beside, Floor * (0.28f + 0.72f * Churned + 0.25f * Bare)) * (1.0f - 0.7f * Mat);
		float Tx = (T.x * 2.0f - 1.0f) * Rough, Ty = (T.y * 2.0f - 1.0f) * Rough;
		// (the way she drove is Went; its right is Went turned clockwise; the torn picture lies turned on the field)
		Out.Lean = Two(Went.y * Right + Went.x * Ahead + 0.819f * Tx - 0.574f * Ty, Went.y * Ahead - Went.x * Right + 0.574f * Tx + 0.819f * Ty) * (How.x * (1.0f - None));
		return Out;
	}
};
