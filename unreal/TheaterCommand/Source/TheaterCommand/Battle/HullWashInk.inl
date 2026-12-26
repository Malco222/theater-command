// THE INK OF THE WATER ON A SHIP'S PLATING (the row "hullsea", 25 December 2026): one text for two compilers, as
// Battle/SeaFoamInk.inl is. In the game it is the text of the Custom node of M_HullWash (Tools/build_content.py, build_hull_wash); in
// the cloud the C++ compiler takes the same lines (Tools/fleet_sea), so what is drawn there is what the graphics chip runs. Hence
// only what both read alike: float, float2 to float4, the plain functions, no loops, one struct; FS_TEXTURE, FS_GIVEN, FS_READ and
// FS_OUT are each side's own. The picture read is FleetSwell::MakeLace's.

struct HullWashFns
{
	float2 Two(float X, float Y) { return float2(X, Y); }
	float Ease(float A, float B, float X)
	{
		float T = saturate((X - A) / (B - A));
		return T * T * (3.0f - 2.0f * T);
	}

	// One point of the sheet: the light it sends the eye, and how much of her plating it hides. Flow: metres aft and up in the
	// thrown water's own pattern; Hull: the same on her plates; with how each runs across the picture (a point to the right, a point
	// down). Mark: thrown water, streaks running off, clear water, all of it by the last. Told: the sky the water gives back, how the
	// sun falls on the foam. Froth: the foam's white, Water: the sky it mirrors, Deep: the sea's own dark.
	float3 Lay(float2 Flow, float2 FlowX, float2 FlowY, float2 Hull, float2 HullX, float2 HullY, float4 Mark, float2 Told, float3 Froth, float3 Water, float3 Deep, FS_TEXTURE(Lace), FS_OUT(float) Hides)
	{
		float Most = max(max(sqrt(FlowX.x * FlowX.x + FlowX.y * FlowX.y), sqrt(FlowY.x * FlowY.x + FlowY.y * FlowY.y)), 1e-4f);
		// (thrown up, it is drawn out upward: tongues and holes taller than they are wide)
		float4 Broad = FS_READ(Lace, Two(Flow.x * 0.071f, Flow.y * 0.031f + 0.13f), Two(FlowX.x * 0.071f, FlowX.y * 0.031f), Two(FlowY.x * 0.071f, FlowY.y * 0.031f));
		float2 Near = Two(Flow.x * 0.29f + 0.22f * Broad.w, Flow.y * 0.165f);
		float4 Raft = FS_READ(Lace, Near, Two(FlowX.x * 0.29f, FlowX.y * 0.165f), Two(FlowY.x * 0.29f, FlowY.y * 0.165f));
		float4 Fine = FS_READ(Lace, Near * 3.7f + Two(0.31f, 0.17f), Two(FlowX.x * 1.073f, FlowX.y * 0.6105f), Two(FlowY.x * 1.073f, FlowY.y * 0.6105f));
		float Far = saturate(Most * 2.6f - 0.35f);
		float Net = lerp(0.38f * Raft.x + 0.62f * Fine.x, Broad.x, 0.26f + 0.44f * Far);
		float Thick = saturate(Mark.x);
		float New = lerp(Ease(0.0f, 0.40f, Thick * 1.36f - 0.98f * Net - 0.12f * Fine.y - 0.10f), Thick * (0.40f + 0.50f * Thick), Far);
		// (what runs off her: a sheen of thin broad runs, some of them white, where it runs together; never a comb of them)
		float4 Runs = FS_READ(Lace, Two(Hull.x * 0.193f + 0.11f * Broad.y, Hull.y * 0.041f - 0.05f * Raft.w), Two(HullX.x * 0.193f, HullX.y * 0.041f), Two(HullY.x * 0.193f, HullY.y * 0.041f));
		float Wets = saturate(Mark.y) * saturate(1.9f * Broad.w - 0.35f);
		float Threads = lerp(Ease(0.30f + 0.62f * Runs.x, 0.85f + 0.62f * Runs.x, Wets) * (0.18f + 0.40f * Fine.y), 0.10f * Wets, Far);
		// (between the tongues it is mist: the holes are never clear)
		float Mist = 0.50f * Thick * (0.55f + 0.45f * Broad.w);
		float Cover = 1.0f - (1.0f - New) * (1.0f - Threads) * (1.0f - Mist);
		float Film = saturate(Mark.z) * (1.0f - Cover) * 0.75f;
		float Heaps = lerp(0.52f + 0.30f * Fine.y + 0.30f * Raft.y * (1.0f - 0.4f * Raft.x) + 0.20f * Broad.w, 0.98f, 0.8f * Far);
		// (and it goes up in folds, one before the other: their hollows are in shade)
		float Folds = 0.80f + 0.36f * saturate(1.7f * Broad.y - 0.30f + 0.25f * (Raft.w - 0.5f));
		float White = Heaps * lerp(0.90f, 1.0f, saturate(New * 1.2f)) * Folds;
		// (water over her paint: the sea's own dark, green and milky where there is foam in it)
		float3 Own = Water * (Told.x * 0.55f) + Deep + float3(Water.x * 0.10f, Water.y * 0.22f, Water.z * 0.21f) * saturate(Mark.x * 1.3f);
		float All = saturate(Mark.w);
		Hides = (Cover + Film) * All;
		return (Froth * (White * Told.y * Cover) + Own * Film) * (1.0f / max(Cover + Film, 1e-3f));
	}
};
