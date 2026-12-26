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
		// (read a little aslant along her: straight along, a hole in it came back every 14 metres of her side)
		float4 Broad = FS_READ(Lace, Two(Flow.x * 0.071f, Flow.y * 0.031f + Flow.x * 0.017f + 0.13f), Two(FlowX.x * 0.071f, FlowX.y * 0.031f + FlowX.x * 0.017f), Two(FlowY.x * 0.071f, FlowY.y * 0.031f + FlowY.x * 0.017f));
		// (strands, not cells: cells lay on dark plates like cracked ice. And they lean aft, for she goes on under them)
		float2 Near = Two((Flow.x - 0.55f * Flow.y) * 0.21f + 0.22f * Broad.w, Flow.y * 0.125f + 0.10f * Broad.y), NearX = Two((FlowX.x - 0.55f * FlowX.y) * 0.21f, FlowX.y * 0.125f), NearY = Two((FlowY.x - 0.55f * FlowY.y) * 0.21f, FlowY.y * 0.125f);
		float4 Raft = FS_READ(Lace, Near, NearX, NearY);
		// (and in the strands threads: the picture's long streaks, turned upright)
		float4 Fine = FS_READ(Lace, Two(Flow.y * 0.115f + 0.17f, (Flow.x - 0.55f * Flow.y) * 0.105f + 0.06f * Raft.w), Two(FlowX.y * 0.115f, (FlowX.x - 0.55f * FlowX.y) * 0.105f), Two(FlowY.y * 0.115f, (FlowY.x - 0.55f * FlowY.y) * 0.105f));
		float Far = saturate(Most * 2.6f - 0.35f);
		float Net = lerp(0.70f * Raft.x + 0.30f * (1.0f - Fine.z), Broad.x, 0.26f + 0.44f * Far);
		// (its top is no line drawn along her: here a tongue leaps, there it has fallen back already, the more so the higher)
		float2 Tall = Two((Flow.x - 1.1f * Flow.y) * 0.117f + 0.41f, Flow.y * 0.013f + Flow.x * 0.023f + 0.37f);
		float4 Leaps = FS_READ(Lace, Tall, Two((FlowX.x - 1.1f * FlowX.y) * 0.117f, FlowX.y * 0.013f + FlowX.x * 0.023f), Two((FlowY.x - 1.1f * FlowY.y) * 0.117f, FlowY.y * 0.013f + FlowY.x * 0.023f));
		float Tongue = saturate(0.5f + 1.35f * (0.60f * Leaps.w + 0.40f * (1.0f - Leaps.x) - 0.5f));
		// (by the sea it is whole; the tongues are for what is thrown above that)
		float Thick = saturate(Mark.x * lerp(0.86f + 0.30f * Tongue, 0.28f + 1.30f * Tongue, Ease(0.5f, 6.0f, Flow.y)));
		float New = lerp(Ease(0.0f, 0.40f, Thick * 1.36f - 0.98f * Net - 0.12f * Fine.y - 0.10f), Ease(0.0f, 0.50f, Thick * 1.40f - 0.80f * Broad.x - 0.06f) * (0.40f + 0.50f * Thick), Far);
		// (what runs off her: a sheen of thin broad runs, some of them white, where it runs together; never a comb of them. The
		// picture's long streaks, turned upright: its cells lay on dark steel as curls of paint)
		float4 Runs = FS_READ(Lace, Two(Hull.y * 0.052f, Hull.x * 0.151f + 0.09f * Broad.w), Two(HullX.y * 0.052f, HullX.x * 0.151f), Two(HullY.y * 0.052f, HullY.x * 0.151f));
		float Wets = saturate(Mark.y) * saturate(1.9f * Broad.w - 0.35f);
		float Threads = lerp(Ease(1.15f - 0.62f * Wets, 1.55f - 0.62f * Wets, Runs.z + 0.30f * Raft.w) * Wets * (0.08f + 0.26f * Broad.w), 0.10f * Wets, Far);
		// (between the tongues it is mist: the holes are never clear. It ends in rags as they do: on dark plates in the shade a
		// smooth edge of it stands out as a pane of frosted glass)
		float Rag = 0.55f * Raft.x + 0.45f * Broad.x;
		float Mist = 0.50f * Thick * (0.55f + 0.45f * Broad.w) * lerp(Ease(0.0f, 0.55f, 1.45f * Thick - 0.62f * Rag - 0.08f), 1.0f, 0.3f * Far);
		float Cover = 1.0f - (1.0f - New) * (1.0f - Threads) * (1.0f - Mist);
		float Film = Ease(0.0f, 0.60f, saturate(Mark.z) * 1.30f - 0.50f * Rag) * saturate(Mark.z * 1.6f) * (1.0f - Cover) * (0.75f + 0.20f * Ease(0.70f, 1.0f, Mark.z)); // (a wave that stands at her side, not a film: her paint is gone under it)
		float Heaps = lerp(0.54f + 0.10f * Fine.z + 0.10f * (1.0f - Raft.x) + 0.05f * Raft.y + 0.36f * Raft.w + 0.14f * Broad.w, 0.98f, 0.8f * Far);
		// (and it goes up in folds, one before the other: their hollows are in shade)
		float Folds = 0.66f + 0.42f * saturate(1.5f * (0.55f * Fine.w + 0.45f * Raft.w) - 0.25f) + 0.26f * (Tongue - 0.5f) + 0.16f * (Raft.w - 0.5f);
		float White = Heaps * lerp(0.90f, 1.0f, saturate(New * 1.2f)) * Folds;
		// (water over her paint: the sea's own dark, green and milky where there is foam in it, and as bright as the light that falls
		// there. Seen this steeply it mirrors little of the sky: more of it lay as a gray fog on a black hull)
		float3 Own = float3(Water.x * 0.13f, Water.y * 0.20f, Water.z * 0.22f) * Told.x + Deep + float3(Water.x * 0.09f, Water.y * 0.19f, Water.z * 0.18f) * (saturate(Mark.x * 1.3f) * Told.y * Told.y);
		// (and it lies in folds of its own, as the sea beside it does: in one even shade it is a coat of paint)
		Own = Own * (0.62f + 0.55f * Broad.w + 0.35f * Raft.w);
		float All = saturate(Mark.w);
		Hides = (Cover + Film) * All;
		return (Froth * (White * Told.y * Cover) + Own * Film) * (1.0f / max(Cover + Film, 1e-3f));
	}
};
