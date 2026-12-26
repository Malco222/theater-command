// THE INK OF THE SHIPS' FOAM ON THE STAGE'S SEA (the row "seafoam", 24 December 2026): one text for two compilers, as
// Battle/FleetSeaInk.inl is. In the game it is the text of the Custom nodes of M_SeaFoam and of M_StageSea's whitecaps near the
// eye (Tools/build_content.py, build_sea_foam and build_stage_sea); in the cloud the C++ compiler takes the same lines
// (Tools/fleet_sea), so what is tested and drawn there is what the graphics chip runs. Hence only what both read alike: float,
// float2 to float4, the plain functions, no loops, one struct; FS_TEXTURE, FS_GIVEN, FS_READ and FS_OUT are each side's own.
//
// The picture read is FleetSwell::MakeLace's: red a net of bubble rafts whose shares are even (as much of it lies under 0.3 as
// 0.3 of the sea), green fine bubbles, blue the wind's streaks, alpha slow patches. It is read by the place on the sea, so foam
// lies still on the water while the ship that made it goes on.

struct SeaFoamFns
{
	float2 Two(float X, float Y) { return float2(X, Y); }
	float Ease(float A, float B, float X)
	{
		float T = saturate((X - A) / (B - A));
		return T * T * (3.0f - 2.0f * T);
	}

	// How much of a point foam covers (0 to 1) and how white that foam is. At: metres on the sea, Gx and Gy how it runs across the
	// picture (a point to the right, a point down). Fresh: thick new foam, torn only at its edge. Old: thin foam, a net with the
	// water showing through, then threads, then nothing.
	float2 Torn(float2 At, float2 Gx, float2 Gy, float Fresh, float Old, FS_TEXTURE(Lace))
	{
		float Most = max(max(sqrt(Gx.x * Gx.x + Gx.y * Gx.y), sqrt(Gy.x * Gy.x + Gy.y * Gy.y)), 1e-4f);
		// (three sizes of it, each turned from the last: 41 m, 9 m and 2.3 m a picture; the slow patches of the first pull the
		// others about, so that no repeat shows along a wake)
		float4 Wide = FS_READ(Lace, Two(At.x * 0.0211f + At.y * 0.0122f, At.y * 0.0211f - At.x * 0.0122f), Two(Gx.x * 0.0211f + Gx.y * 0.0122f, Gx.y * 0.0211f - Gx.x * 0.0122f), Two(Gy.x * 0.0211f + Gy.y * 0.0122f, Gy.y * 0.0211f - Gy.x * 0.0122f));
		float2 Near = Two(At.x * 0.111f + 0.30f * Wide.w, At.y * 0.111f - 0.24f * Wide.w);
		float4 Raft = FS_READ(Lace, Near, Gx * 0.111f, Gy * 0.111f);
		float4 Fine = FS_READ(Lace, Two(Near.y * 3.9f + 0.31f, 0.17f - Near.x * 3.9f), Two(Gx.y, -Gx.x) * 0.433f, Two(Gy.y, -Gy.x) * 0.433f);
		// (where a point of the picture holds many bubbles the net has no holes left to show, and the broad one takes over)
		float Far = saturate(Most * 1.1f - 0.25f), Broad = 0.26f + 0.50f * saturate(Most * 2.2f - 0.15f);
		float Net = lerp(Raft.x * 0.64f + Fine.x * 0.36f, Wide.x, Broad);
		// (seen from high up a wake is still no painted band: it is patchy over ten and twenty metres. From higher yet those run
		// together too, before the picture's own 41 m show along it like a ladder)
		float Patchy = lerp(0.42f + 0.78f * Wide.x + 0.38f * Wide.w, 1.0f, saturate(Most * 0.60f - 0.95f));
		float Much = saturate(Old), Thick = saturate(Fresh);
		// (old foam: what lies under its share of the net; thin threads first go dull, then go)
		float Thin = lerp(Ease(0.06f + 0.70f * Net, 0.34f + 0.70f * Net, Much) * (0.30f + 0.70f * Much), Much * (0.25f + 0.65f * Much) * Patchy, Far);
		float New = lerp(Ease(0.0f, 0.42f, Thick * 1.34f - 0.76f * Net - 0.14f * Fine.y - 0.16f * Raft.w + 0.04f), Thick * (0.55f + 0.42f * Thick) * lerp(Patchy, 1.0f, 0.5f * Thick), Far);
		float Cover = 1.0f - (1.0f - Thin) * (1.0f - New);
		// (how white: bubbles in heaps, the heaps' own shade, broad patches lighter and duller; old foam greyer than new)
		// (what stands in it is the threads it is torn along, and bubbles of a hand's width. The bubbles of the 9 m picture are half
		// a metre wide, each with its own dark rim: more than a breath of them is cobblestones beside a bow)
		float Heaps = lerp(0.08f + 0.36f * Fine.y + 0.16f * Raft.y * (1.0f - 0.45f * Raft.x) + 0.44f * (1.0f - Raft.x) + 0.40f * Raft.w, 0.78f, 0.8f * Far);
		// (thick and new it is no net of threads yet but one tumbled heap: its bubbles too small to see, its humps in light and its hollows in shade)
		Heaps = lerp(Heaps, 0.36f + 0.06f * Raft.y + 0.10f * (1.0f - Fine.x) + 0.24f * Fine.w + 0.42f * Raft.w, 0.75f * Thick * Thick * (1.0f - Far));
		float White = Heaps * (0.62f + 0.28f * lerp(Wide.y, Raft.w, 0.75f * Thick * Thick * (1.0f - Far)) + 0.34f * Wide.w) * lerp(0.62f, 1.0f, saturate(New * 1.15f));
		return Two(saturate(Cover), White);
	}

	// One point of the foam's sheet: the light it sends the eye, and how much of what lies under it that hides. Mark: the sheet's
	// colour there (fresh foam, old foam, the wave's own water, how much of all of it), Told: how much of the sky that water
	// gives back and how the sun falls on the foam. Froth: the foam's white, Water: the sky the water mirrors, Deep: the sea's own dark.
	float3 Lay(float2 At, float2 Gx, float2 Gy, float4 Mark, float2 Told, float3 Froth, float3 Water, float3 Deep, FS_TEXTURE(Lace), FS_OUT(float) Hides)
	{
		float2 Foam = Torn(At, Gx, Gy, Mark.x, Mark.y, FS_GIVEN(Lace));
		float Cover = Foam.x * saturate(Mark.w * 1.5f);
		// (a wave's face, darker and lighter with the chop that runs over it; under thick foam the water is milky and green)
		float Milk = saturate(Mark.x * 0.9f + Mark.y * 0.5f);
		float Shows = saturate(Mark.z) * saturate(Mark.w * 1.5f);
		float3 Own = Water * Told.x + Deep + float3(Water.x * 0.11f, Water.y * 0.25f, Water.z * 0.23f) * Milk;
		float Under = Shows * (1.0f - Cover);
		Hides = Cover + Under;
		return (Froth * (Foam.y * Told.y * Cover) + Own * Under) * (1.0f / max(Hides, 1e-3f));
	}

	// The stage's whitecaps near the eye: their picture, three points a metre, shows there as a flat white patch. Head and Tail: how
	// much of each that picture has; what comes back is as much of each, eaten into by the same lace: a crest of heaped bubbles,
	// some of it thin enough for the water to show through, going to threads at its edges and as it dies. How: 0 as they were, 1 all of it.
	// Crisp: 1 for the sea battle's torn waves (Battle/SeaCaps.h), which close by are made anew out of the lace; 0 leaves them as How has them.
	float2 Capped(float2 At, float2 Gx, float2 Gy, float Head, float Tail, float How, float Crisp, FS_TEXTURE(Lace))
	{
		float2 Made = Two(Head, Tail);
		FS_BRANCH if (How * (Head + Tail) > 0.001f)
		{
			float Most = max(max(sqrt(Gx.x * Gx.x + Gx.y * Gx.y), sqrt(Gy.x * Gy.x + Gy.y * Gy.y)), 1e-4f), Far = saturate(Most * 1.1f - 0.25f);
			float4 Wide = FS_READ(Lace, Two(At.x * 0.0211f + At.y * 0.0122f, At.y * 0.0211f - At.x * 0.0122f), Two(Gx.x * 0.0211f + Gx.y * 0.0122f, Gx.y * 0.0211f - Gx.x * 0.0122f), Two(Gy.x * 0.0211f + Gy.y * 0.0122f, Gy.y * 0.0211f - Gy.x * 0.0122f));
			float2 Near = At * 0.131f;
			float4 Raft = FS_READ(Lace, Near, Gx * 0.131f, Gy * 0.131f);
			float4 Fine = FS_READ(Lace, Two(Near.y * 3.3f + 0.31f, 0.17f - Near.x * 3.3f), Two(Gx.y, -Gx.x) * 0.432f, Two(Gy.y, -Gy.x) * 0.432f);
			float Eaten = lerp(0.62f * Raft.x + 0.38f * Fine.x, 0.5f, Far), Body = Head * lerp(0.52f + 0.66f * Raft.w, 0.9f, Far);
			float Crest = Ease(0.0f, 0.75f, 1.30f * Body - 0.98f * Eaten + 0.08f * Head);
			// (how white: heaps and hollows in it, no two of them alike)
			float Heaps = lerp(0.14f + 0.34f * Fine.y + 0.56f * Raft.y * (0.45f + 0.55f * Fine.x), 0.50f, Far);
			float White = Heaps * (0.55f + 0.62f * Wide.w) * (0.62f + 0.60f * Crest);
			float Thin = saturate(Tail * 1.7f + Head * 0.4f), Threads = Ease(0.10f + 0.80f * Eaten, 0.50f + 0.80f * Eaten, Thin) * (0.25f + 0.75f * Thin) * lerp(0.45f + 0.75f * Fine.y, 0.82f, Far);
			Made = Two(lerp(Head, saturate(Crest * White), How), lerp(Tail, saturate(Threads * (1.0f - Crest)), How));
			// (close by, where a point of their picture covers many of the screen's, it is a smooth smear like spilled milk, and half
			// torn a smear with lace on it. There all of it is lace: what was a faint edge is threads, and only its heart is whole)
			float By = Ease(0.85f, 0.12f, Most) * saturate(Crisp);
			float Holes = 0.46f * Raft.x + 0.54f * Fine.x, Heart = saturate(Head * 1.6f) * (0.50f + 0.62f * Raft.w);
			float Whole = Ease(0.0f, 0.85f, 1.50f * Heart - 0.96f * Holes), Rags = Ease(0.58f * Holes, 0.40f + 0.58f * Holes, saturate(Head * 1.25f + Tail * 2.4f));
			float Bright = (0.10f + 0.40f * Fine.y + 0.62f * Raft.y * (0.35f + 0.65f * Fine.x) + 0.30f * Whole) * (0.62f + 0.55f * Wide.w);
			Made = Two(lerp(Made.x, saturate(Whole * Bright), By), lerp(Made.y, saturate(Rags * (0.34f + 0.62f * Fine.y) * (1.0f - Whole)), By));
		}
		return Made;
	}
};
