// THE SHIPS' STEEL ON THE CHIP (the owner, 23 December 2026: "remember i want it to be gritty and dark not pristine"): the one
// text that the material M_ShipSteel's Custom node holds (Tools/build_content.py, build_ship_steel) and that the cloud's
// picture maker and test (Tools/ship_grit) compile as C++ through stand-ins for the shader's types, so that the steel seen in
// the cloud's pictures is the steel the Mac draws. The common part of C++ and HLSL only: float to float3 by name, no swizzles
// of more than one, fixed loops, one struct.
//
// A finer ship (Battle/ShipFineMesh) keeps the paint her file gives each point: this lays on it, for each point of the
// picture, what no point of a mesh is near enough to another to hold: her plates and their seams, the hollows between her
// frames, rust that weeps from a seam and runs down, the dark streaks of the rain and the pale ones of the salt, the tide
// marks at her waterline, the planks of a wooden deck, and wet and trodden places on it.
//
// Places are metres in her own frame at rest: x toward her bow, y to starboard, z up from her waterline. Kind says what a
// point is painted as (Battle/ShipGritCore.h's list, carried in the mesh's first texture coordinate). Pixel: how many metres
// of her a point of the picture covers; whatever is finer than that is drawn as its own mean, so nothing shimmers far off.
// Nothing here is lighter than her paint but salt, foam's dried edge and a trodden deck, and rust never has more of any
// colour than the paint under it (the art director, 25 November 2026: rust is told by being dark and warm).
struct ShipGritFns
{
	float Part(float X) { return X - floor(X); }
	float Ease(float A, float B, float X)
	{
		float T = saturate((X - A) / (B - A));
		return T * T * (3.0f - 2.0f * T);
	}
	/** 1 where a mark Size metres across is wider than two points of the picture, 0 where it is under two thirds of one. */
	float Seen(float Size, float Pixel) { return saturate((Size / max(Pixel, 1e-5f) - 0.65f) * 0.75f); }
	float3 Three(float X) { return float3(X, X, X); }
	float3 Mix(float3 A, float3 B, float T) { return A + (B - A) * T; }
	float3 By(float3 A, float3 B) { return float3(A.x * B.x, A.y * B.y, A.z * B.z); }
	float3 Under(float3 A, float3 B) { return float3(min(A.x, B.x), min(A.y, B.y), min(A.z, B.z)); }

	// ---- Chance, the same each time: a number from 0 to 1 for a cell.
	float Of(float X, float Y, float Salt)
	{
		float3 P = float3(Part(X * 0.1031f), Part(Y * 0.1030f), Part((X + Salt * 7.0f) * 0.0973f));
		float D = P.x * (P.y + 33.33f) + P.y * (P.z + 33.33f) + P.z * (P.x + 33.33f);
		return Part((P.x + D + P.y + D) * (P.z + D) + Salt * 0.381966f);
	}
	/** Smooth noise, 0 to 1 about a half, its cells one across. */
	float Noise(float X, float Y, float Salt)
	{
		float Cx = floor(X);
		float Cy = floor(Y);
		float U = X - Cx;
		float V = Y - Cy;
		U = U * U * (3.0f - 2.0f * U);
		V = V * V * (3.0f - 2.0f * V);
		return lerp(lerp(Of(Cx, Cy, Salt), Of(Cx + 1.0f, Cy, Salt), U), lerp(Of(Cx, Cy + 1.0f, Salt), Of(Cx + 1.0f, Cy + 1.0f, Salt), U), V);
	}
	/** Three sizes of it, each half as strong as the last; what is finer than the picture is left at its mean. */
	float Cloud(float X, float Y, float Size, float Pixel, float Salt)
	{
		float A = (Noise(X / Size, Y / Size, Salt) - 0.5f) * Seen(Size, Pixel);
		float B = (Noise(X / Size * 2.17f + 9.1f, Y / Size * 2.17f, Salt + 1.0f) - 0.5f) * Seen(Size * 0.46f, Pixel);
		float C = (Noise(X / Size * 4.71f, Y / Size * 4.71f + 5.3f, Salt + 2.0f) - 0.5f) * Seen(Size * 0.21f, Pixel);
		return 0.5f + (A + 0.5f * B + 0.25f * C) / 1.2f;
	}

	/** A seam's line at Gap metres from its middle, Wide across: 1 on it; far off, the share of a point it fills. */
	float Line(float Gap, float Wide, float Pixel)
	{
		float Half = 0.5f * max(Wide, Pixel);
		return saturate((Half - Gap) / max(0.5f * Pixel, 0.15f * Wide) + 0.5f) * Wide / max(Wide, Pixel);
	}

	/**
	 * The rust that weeps down a wall: at most one run to a cell Wide by High metres, which starts somewhere in it and may
	 * hang into the one under it. x: how much of the source's dark crust is on the point, y: of the run's body, z: of the
	 * thin film at its foot.
	 */
	float3 Runs(float X, float Z, float Wide, float High, float Share, float Pixel, float Salt)
	{
		float3 Out = float3(0.0f, 0.0f, 0.0f);
		float Column = floor(X / Wide);
		for (int K = 0; K < 2; ++K)
		{
			float Row = floor(Z / High) + float(K);
			float Has = Of(Column, Row, Salt);
			float Where = Cloud(Column * Wide, Row * High, 11.0f, 0.01f, Salt + 5.0f); // (they come in patches, not evenly)
			float Force = saturate((Share * (0.25f + 2.2f * Ease(0.38f, 0.72f, Where)) - Has) * 14.0f);
			float A = Of(Column, Row, Salt + 1.0f);
			float B = Of(Column, Row, Salt + 2.0f);
			float C = Of(Column, Row, Salt + 3.0f);
			float Top = (Row + 0.35f + 0.6f * A) * High;
			float Long = High * (0.22f + 0.72f * B * B);
			float Middle = (Column + 0.3f + 0.4f * C) * Wide + 0.10f * Wide * (Noise(Z * 1.3f / High, Column, Salt + 4.0f) - 0.5f);
			float Half = Wide * (0.030f + 0.045f * B);
			// (it runs as strands, a few to a run, each as far as it had water for, so its foot is a fringe and not an edge)
			float Strand = Noise(X / Half * 2.3f, Z / High * 0.7f + Column, Salt + 6.0f);
			float Down = (Top - Z) / (Long * lerp(0.7f, 0.35f + 0.95f * Strand, Seen(0.45f * Half, Pixel))); // (0 at its source, 1 at its foot)
			float Broad = Half * (1.0f + 0.9f * saturate(Down));
			float Off = abs(X - Middle) / max(Broad, 0.6f * Pixel);
			float Thin = saturate(Broad / max(0.6f * Pixel, 1e-5f)); // (thinner than a point of the picture: fainter, no wider)
			float On = Force * Thin * Ease(1.15f, 0.1f, Off) * Ease(-0.02f, 0.03f, Down) * (0.72f + 0.5f * (Strand - 0.2f));
			float Run = On * Ease(1.0f, 0.0f, Down);
			Out = Out + float3(Run * Ease(0.18f, 0.0f, Down), Run * Ease(0.75f, 0.1f, Down), Run);
		}
		return float3(saturate(Out.x), saturate(Out.y), saturate(Out.z));
	}

	/** Rust of those three laid on a paint: never more of any colour than the paint has. */
	float3 Rusted(float3 Paint, float3 Run, float Strong)
	{
		float3 Film = Under(Paint * 0.9f, float3(0.2048f, 0.0781f, 0.0278f));
		float3 Body = Under(Paint * 0.8f, float3(0.1166f, 0.0385f, 0.0151f));
		float3 Crust = Under(Paint * 0.5f, float3(0.0385f, 0.0134f, 0.0077f));
		float3 Out = Mix(Paint, Film, 0.45f * Run.z * Strong);
		Out = Mix(Out, Body, 0.72f * Run.y * Strong);
		return Mix(Out, Crust, 0.85f * Run.x * Strong);
	}

	/**
	 * The steel at a point. Face: the way it faces, in her frame. Paint: her paint there (linear). Strong: how much of all
	 * this is laid, 1 as made. Out: the colour, and Finish: x its roughness, y its specular; Lean: what her facing leans by
	 * (added to it, her frame). At Strong 0 the paint, 0.55 and 0.4 (what the older steel has), and no lean.
	 */
	float3 Steel(float3 At, float3 Face, float3 Paint, float Kind, float Pixel, float Her, float Strong, SG_OUT(float3) Finish, SG_OUT(float3) Lean)
	{
		Finish = float3(0.55f, 0.4f, 0.0f);
		Lean = float3(0.0f, 0.0f, 0.0f);
		if (Kind < 0.5f || Strong <= 0.0f)
		{
			return Paint;
		}
		float Up = Face.z;
		float Wall = Ease(0.75f, 0.45f, abs(Up));
		float Floor = Ease(0.7f, 0.9f, Up);
		// (along a wall: her length, or across her where it faces fore or aft)
		float Across = Ease(0.6f, 0.8f, abs(Face.x));
		float Along = lerp(At.x, At.y + 300.0f, Across) + Her * 37.0f;
		float3 Out = Paint;
		float Rough = 0.55f;
		float Spec = 0.4f;
		bool bHull = Kind < 1.5f;
		bool bUpper = Kind > 1.5f && Kind < 2.5f;
		bool bDeck = Kind > 2.5f && Kind < 3.5f;
		bool bPlanks = Kind > 3.5f && Kind < 4.5f;
		bool bUnder = Kind > 4.5f && Kind < 6.5f;

		if ((bHull || bUpper) && Wall > 0.0f)
		{
			// Her plates: a tone of its own each, a dark seam round it, the hollows the sea has beaten in between her frames.
			float High = bHull ? 2.05f : 1.55f;
			float Long = bHull ? 7.4f : 3.1f;
			float Strake = floor(At.z / High + 0.13f);
			float Shift = Of(Strake, 3.0f, 11.0f + Her) * Long;
			float Plate = floor((Along + Shift) / Long);
			float Tone = Of(Plate, Strake, 12.0f + Her) - 0.5f;
			float Fresh = Ease(0.93f, 0.97f, Of(Plate, Strake, 13.0f + Her)); // (a plate or two painted since the others)
			Out = Out * (1.0f + Wall * Strong * (0.13f * Tone * Seen(High, Pixel) - 0.10f * Fresh));
			float GapZ = abs(Part(At.z / High + 0.13f + 0.5f) - 0.5f) * High;
			float GapX = abs(Part((Along + Shift) / Long + 0.5f) - 0.5f) * Long;
			float Seam = max(Line(GapZ, 0.030f, Pixel), 0.8f * Line(GapX, 0.022f, Pixel));
			Out = Out * (1.0f - 0.42f * Seam * Wall * Strong);
			if (bHull)
			{
				float Frame = 0.72f;
				float Worked = Cloud(Along, At.z * 1.7f, 9.0f, Pixel, 14.0f + Her);
				float Beaten = Ease(0.42f, 0.75f, Worked) * Ease(8.5f, 1.0f, At.z) * Seen(Frame, Pixel) * Wall * Strong;
				float Swing = sin(Along * 6.2832f / Frame);
				Lean.x = 0.085f * Beaten * Swing * (1.0f - Across);
				Lean.z = 0.05f * Beaten * sin((At.z / High + 0.13f) * 6.2832f);
			}
			// The rain's dark streaks and the salt's pale ones, drawn long down the wall, none quite straight, thick in some
			// places and thin in others.
			float Slow = Cloud(Along, At.z * 0.8f, 14.0f, Pixel, 21.0f + Her);
			float Bend = Along + 0.22f * (Noise(Along * 0.7f, At.z * 0.45f, 26.0f + Her) - 0.5f);
			float Much = Ease(0.30f, 0.72f, Cloud(Along, At.z * 0.45f, 3.6f, Pixel, 27.0f + Her));
			float Streak = 0.9f * (Noise(Bend * 2.6f, At.z * 0.21f, 22.0f + Her) - 0.5f) * Seen(0.38f, Pixel) + 0.7f * (Noise(Bend * 7.3f, At.z * 0.34f, 23.0f + Her) - 0.5f) * Seen(0.14f, Pixel)
				+ 0.5f * (Noise(Bend * 0.7f, At.z * 0.19f, 24.0f + Her) - 0.5f) * Seen(1.4f, Pixel);
			float Grime = saturate(0.24f + 1.15f * Streak * (0.25f + 0.75f * Much) + 0.8f * (Slow - 0.5f) + 0.22f * (Much - 0.5f));
			Out = By(Out, Mix(float3(1.0f, 1.0f, 1.0f), float3(0.52f, 0.495f, 0.45f), Grime * Wall * Strong));
			float Pale = saturate(1.5f * (Noise(Bend * 1.9f + 40.0f, At.z * 0.24f, 25.0f + Her) - 0.58f) * Seen(0.5f, Pixel)) * Ease(9.0f, 2.0f, At.z) * Much;
			// Rust: long weeps down her side, short ones on her upper works.
			float3 Run = bHull ? Runs(Along, At.z, 0.95f, 2.6f, 0.42f, Pixel, 31.0f + Her) : Runs(Along, At.z, 0.7f, 1.45f, 0.26f, Pixel, 41.0f + Her);
			float3 Wide = bHull ? Runs(Along + 0.4f, At.z + 0.9f, 3.1f, 5.2f, 0.30f, Pixel, 36.0f + Her) : float3(0.0f, 0.0f, 0.0f);
			Run = float3(max(Run.x, Wide.x), max(Run.y, 0.8f * Wide.y), max(Run.z, 0.8f * Wide.z));
			// (and along a seam here and there, a thin line of it)
			float Bled = Seam * Ease(0.60f, 0.78f, Cloud(Along, At.z * 2.0f, 5.0f, Pixel, 33.0f + Her));
			Run.y = max(Run.y, 0.8f * Bled);
			Run.z = max(Run.z, Bled);
			Out = Rusted(Out, Run, Wall * Strong);
			Rough = lerp(Rough, 0.78f, Wall * Strong * saturate(max(Run.z, 0.6f * Grime)));
			if (bHull)
			{
				// Her waterline: wet and dark where the sea washes, the salt's ragged edge over it.
				float Edge = 0.25f + 0.75f * Cloud(Along, 0.0f, 9.0f, Pixel, 51.0f + Her) + 0.30f * (Noise(Along * 2.7f, 1.0f, 52.0f + Her) - 0.5f) * Seen(0.4f, Pixel) + 0.16f * (Noise(Along * 8.1f, 2.0f, 54.0f + Her) - 0.5f) * Seen(0.13f, Pixel);
				float Wet = Ease(Edge + 0.45f, Edge - 0.25f, At.z) * Wall * Strong;
				float Tide = Ease(Edge + 1.9f, Edge + 0.2f, At.z) * (1.0f - Ease(Edge + 0.45f, Edge, At.z)) * (0.25f + 0.75f * Cloud(Along, At.z * 3.0f, 1.3f, Pixel, 53.0f + Her));
				Out = Mix(Out, float3(0.560f, 0.586f, 0.573f), 0.30f * saturate(0.8f * Tide + 0.5f * Pale) * Wall * Strong);
				Out = By(Out, Mix(float3(1.0f, 1.0f, 1.0f), float3(0.50f, 0.54f, 0.52f), Wet));
				Rough = lerp(Rough, 0.22f, Wet);
				Spec = lerp(Spec, 0.6f, Wet);
			}
		}
		if ((bHull || bUpper) && Floor > 0.0f)
		{
			bDeck = true; // (a ledge or a roof in her side's paint is trodden and wet as a deck is)
		}
		if (bDeck && Floor > 0.0f)
		{
			// A steel deck: its plates, trodden pale, oiled and wet in places, rust in the wet.
			float Tone = Of(floor(At.x / 6.2f + Her), floor(At.y / 1.85f), 61.0f + Her) - 0.5f;
			float Seam = max(Line(abs(Part(At.y / 1.85f + 0.5f) - 0.5f) * 1.85f, 0.025f, Pixel), Line(abs(Part(At.x / 6.2f + 0.5f) - 0.5f) * 6.2f, 0.025f, Pixel));
			float Trod = Cloud(At.x, At.y * 1.6f, 3.4f, Pixel, 62.0f + Her);
			// (wide and soft, their edges broken by a fine grain: patches with a hard edge read as camouflage from the air)
			float Grain = 0.30f * (Noise(At.x * 5.3f, At.y * 6.1f, 66.0f + Her) - 0.5f) * Seen(0.18f, Pixel);
			float Pool = Ease(0.42f, 0.98f, Cloud(At.x * 0.45f, At.y, 3.1f, Pixel, 63.0f + Her) + Grain);
			float Oil = Ease(0.60f, 1.00f, Cloud(At.x * 0.6f, At.y, 1.1f, Pixel, 64.0f + Her) + Grain);
			float Bare = Ease(0.52f, 1.00f, Cloud(At.x * 0.5f, At.y, 1.3f, Pixel, 65.0f + Her) + 1.6f * Grain);
			float3 Laid = Out * (1.0f + 0.12f * Tone * Seen(1.2f, Pixel) + 0.42f * (Trod - 0.5f)) * (1.0f - 0.40f * Seam);
			Laid = Rusted(Laid, float3(0.0f, 0.4f * Bare, 0.8f * Bare), 0.8f);
			Laid = Laid * (1.0f - 0.38f * Oil) * (1.0f - 0.44f * Pool);
			Out = Mix(Out, Laid, Floor * Strong);
			Rough = lerp(Rough, lerp(0.72f, 0.16f, max(Pool, 0.55f * Oil)), Floor * Strong);
			Spec = lerp(Spec, 0.55f, Pool * Floor * Strong);
		}
		if (bPlanks && Floor > 0.0f)
		{
			// A wooden deck: planks a hand and a half across laid along her, tarred seams, butts that step from plank to plank.
			float Wide = 0.165f;
			float Plank = floor(At.y / Wide);
			float Shift = Of(Plank, 1.0f, 71.0f + Her) * 6.6f;
			float Butt = floor((At.x + Shift) / 6.6f);
			float Tone = Of(Plank, Butt, 72.0f + Her) - 0.5f;
			float Seam = Line(abs(Part(At.y / Wide + 0.5f) - 0.5f) * Wide, 0.016f, Pixel);
			float End = Line(abs(Part((At.x + Shift) / 6.6f + 0.5f) - 0.5f) * 6.6f, 0.014f, Pixel);
			float Grain = (Noise(At.x * 3.0f, At.y * 61.0f, 73.0f) - 0.5f) * Seen(0.016f, Pixel);
			float Trod = Cloud(At.x * 0.4f, At.y * 1.4f, 5.2f, Pixel, 74.0f + Her);
			// (each plank drinks the wet and the oil in its own way, so their edges run from plank to plank)
			float Own = 0.26f * Tone * Seen(Wide, Pixel);
			float Pool = Ease(0.42f, 0.98f, Cloud(At.x * 0.3f, At.y * 1.1f, 3.3f, Pixel, 75.0f + Her) + Own);
			float Stain = Ease(0.55f, 1.00f, Cloud(At.x * 0.4f, At.y, 1.5f, Pixel, 76.0f + Her) + Own);
			float Grey = saturate(0.45f + 1.1f * (Trod - 0.5f)); // (sun and salt take its colour)
			float Light = 0.3f * Out.x + 0.59f * Out.y + 0.11f * Out.z;
			float3 Laid = Mix(Out, Three(Light * 0.86f), 0.68f * Grey) * 0.90f;
			Laid = Laid * (1.0f + 0.30f * Tone * Seen(Wide, Pixel) + 0.16f * Grain + 0.34f * (Trod - 0.5f));
			Laid = Laid * (1.0f - 0.68f * max(Seam, End)) * (1.0f - 0.36f * Stain);
			Laid = By(Laid, Mix(float3(1.0f, 1.0f, 1.0f), float3(0.52f, 0.49f, 0.46f), Pool));
			Out = Mix(Out, Laid, Floor * Strong);
			Rough = lerp(Rough, lerp(0.82f, 0.20f, Pool), Floor * Strong);
			Spec = lerp(Spec, 0.5f, Pool * Floor * Strong);
		}
		if (Kind > 7.5f && Floor > 0.0f)
		{
			// A flight deck: painted planks laid across her, steel strips let in at every seventh metre, rubber and oil dark down
			// the middle where the aircraft run, the paint worn through to grey wood along their tracks.
			float Wide = 0.152f;
			float Plank = floor(At.x / Wide);
			float Tone = Of(Plank, floor(At.y / 5.1f + Of(Plank, 1.0f, 96.0f)), 95.0f + Her) - 0.5f;
			float Seam = Line(abs(Part(At.x / Wide + 0.5f) - 0.5f) * Wide, 0.012f, Pixel);
			float Strip = Line(abs(Part(At.x / 7.3f + 0.5f) - 0.5f) * 7.3f, 0.10f, Pixel);
			float Middle = Ease(9.0f, 2.0f, abs(At.y));
			float Tyre = saturate(0.5f + 1.6f * (Noise(At.y * 2.7f, At.x * 0.031f, 97.0f + Her) - 0.5f) * Seen(0.37f, Pixel) + 1.1f * (Noise(At.y * 0.8f, At.x * 0.023f, 98.0f + Her) - 0.5f));
			float Rubber = Tyre * Middle * (0.35f + 0.65f * Cloud(At.x, At.y * 2.0f, 23.0f, Pixel, 99.0f + Her));
			float Bare = Ease(0.55f, 0.85f, Cloud(At.x * 0.22f, At.y, 1.6f, Pixel, 101.0f + Her)) * (0.4f + 0.6f * Middle);
			float Spilt = Ease(0.70f, 0.90f, Cloud(At.x, At.y, 1.5f, Pixel, 104.0f + Her));
			float Slow = Cloud(At.x * 0.5f, At.y, 7.0f, Pixel, 107.0f + Her);
			float Light = 0.3f * Out.x + 0.59f * Out.y + 0.11f * Out.z;
			float3 Laid = Out * (1.0f + 0.26f * Tone * Seen(Wide, Pixel) + 0.34f * (Slow - 0.5f));
			Laid = Mix(Laid, float3(Light * 1.45f, Light * 1.32f, Light * 1.12f), 0.40f * Bare);
			Laid = Laid * (1.0f - 0.52f * Rubber) * (1.0f - 0.40f * Spilt) * (1.0f - 0.45f * Seam) * (1.0f - 0.25f * Strip);
			Out = Mix(Out, Laid, Floor * Strong);
			Rough = lerp(Rough, lerp(0.80f, 0.42f, saturate(0.6f * Rubber + Spilt)), Floor * Strong);
		}
		if (bUnder)
		{
			// Her boot-topping and what is under it: scum in tide marks, weed, the pale crust of what grows there.
			float Lines = Noise(Along * 0.35f, At.z * 9.0f, 82.0f + Her) * 0.6f + 0.4f * Noise(Along * 2.1f, At.z * 21.0f, 84.0f + Her);
			float Scum = Ease(0.45f, 0.78f, Lines) * Ease(0.35f, 0.65f, Cloud(Along, At.z * 5.0f, 4.3f, Pixel, 81.0f + Her));
			float Weed = Ease(0.50f, 0.80f, Cloud(Along, At.z * 1.6f, 0.9f, Pixel, 83.0f + Her)) * Ease(0.4f, 0.6f, Cloud(Along, 0.0f, 7.0f, Pixel, 85.0f + Her));
			Out = Mix(Out, float3(0.115f, 0.125f, 0.110f), 0.45f * Scum * Strong);
			Out = Mix(Out, float3(0.022f, 0.030f, 0.015f), 0.55f * Weed * Strong);
			Rough = lerp(Rough, lerp(0.35f, 0.7f, Scum), Strong);
		}
		if (Kind > 6.5f && Kind < 7.5f)
		{
			// Bare or blacked steel: guns, chains, winches, funnel caps. A little brown where the weather gets at it.
			float Brown = Ease(0.50f, 0.75f, Cloud(Along + At.y, At.z * 1.3f, 0.9f, Pixel, 91.0f + Her));
			Out = Mix(Out, float3(Out.x * 1.0f, Out.y * 0.72f, Out.z * 0.55f), 0.55f * Brown * Strong);
			Rough = lerp(Rough, lerp(0.42f, 0.72f, Brown), Strong);
		}
		Finish = float3(Rough, Spec, 0.0f);
		return Out;
	}

	// ---- What the hits she has taken have left (the row "shipscars", Battle/ShipScarCore.h).

	/**
	 * One mark on her, met with what the ones before it leave at a point. At: the point, Where: the mark, both on her piece
	 * Piece. What: ShipScarCore::Packed's number, under 0 for none. Met: x how sooted the point is (0 to 1), y how much of its
	 * paint is burnt off (over 1, to 2: how wholly a fire has burnt her out there), z how many metres it lies outside the torn
	 * edge of the nearest hole (under 0: in it).
	 */
	float3 Struck(float3 At, float3 Face, float Piece, float3 Where, float What, float3 Met)
	{
		float Whose = floor(What / 64.0f);
		if (What < 0.0f || abs(Whose - Piece) > 0.5f)
		{
			return Met;
		}
		float Sizes = What - 64.0f * Whose;
		float Hole = 0.125f * floor(Sizes);
		bool bBurntOut = Hole > 7.8f; // (ShipScarCore::BurntOut: no hole, but what a fire that had her from end to end leaves)
		Hole = bBurntOut ? 0.0f : Hole;
		float Soot = 32.0f * Part(Sizes);
		float3 Gap = At - Where;
		// (soot goes up with the heat, and aft with the wind of her way)
		float3 Drawn = float3(Gap.x * (Gap.x < 0.0f ? 0.72f : 1.25f), Gap.y, Gap.z * (Gap.z > 0.0f ? 0.62f : 1.7f));
		float Far = length(Drawn) / max(Soot, 0.01f);
		if (Far < 1.3f)
		{
			// (its edge licks out in tongues)
			float Tongue = Noise(Gap.x * 0.9f + Gap.y * 0.7f + Where.x, Gap.z * 0.33f + Gap.y * 0.5f, 111.0f) - 0.5f;
			float Black = Ease(1.0f, 0.12f, Far + 0.5f * Tongue * saturate(2.0f * Far));
			Met.x = 1.0f - (1.0f - Met.x) * (1.0f - Black);
			float Scald = max(2.1f * Hole, 0.42f * Soot);
			Met.y = max(Met.y, Ease(1.0f, 0.35f, length(Gap) / max(Scald, 0.01f)));
			if (bBurntOut)
			{
				Met.y = max(Met.y, 2.0f * Ease(0.95f, 0.45f, Far + 0.7f * Tongue));
			}
		}
		if (Hole > 0.05f)
		{
			// Its edge: where a ball about its middle meets her plating, torn into teeth.
			float Out = length(Gap);
			if (Out < 2.0f * Hole)
			{
				float Down = Gap.x * Face.x + Gap.y * Face.y + Gap.z * Face.z;
				float3 Flat = Gap - Face * Down;
				Flat = Flat / max(length(Flat), 0.001f);
				float A = Flat.x + 0.6f * Flat.y;
				float B = Flat.y + Flat.z;
				float Teeth = 0.55f * Noise(A * 1.9f + Where.x, B * 1.9f + Where.y, 112.0f) + 0.30f * Noise(A * 5.3f, B * 5.3f + Where.x, 113.0f) + 0.15f * Noise(A * 13.0f + Where.y, B * 13.0f, 114.0f);
				Met.z = min(Met.z, Out - Hole * (0.66f + 0.68f * Teeth));
			}
		}
		return Met;
	}

	/** Her steel or her planks as those marks leave them. Paint: what Steel gave there; Finish: Steel's, changed here too. */
	float3 Scarred(float3 At, float3 Face, float3 Paint, float Kind, float Pixel, float3 Met, float3 Was, SG_OUT(float3) Finish)
	{
		Finish = Was;
		if (Met.x < 0.004f && Met.z > 0.6f)
		{
			return Paint;
		}
		float3 Out = Paint;
		bool bWood = (Kind > 3.5f && Kind < 4.5f) || Kind > 7.5f;
		float Along = At.x + 0.8f * At.y;
		float Broad = Cloud(Along, At.z + 0.6f * At.y, 2.4f, Pixel, 115.0f);
		float Fine = Cloud(Along, At.z + 0.7f * At.y, 0.55f, Pixel, 116.0f);
		// Her paint blistered and burnt off: brown and ash-grey steel, a wooden deck charred along its planks.
		float Burnt = Ease(0.20f, 0.75f, Met.y + 0.8f * (Broad - 0.5f) + 0.6f * (Fine - 0.5f));
		float3 Bare = Mix(float3(0.052f, 0.029f, 0.019f), float3(0.088f, 0.082f, 0.077f), Ease(0.45f, 0.70f, Fine) * 0.75f);
		if (bWood)
		{
			Bare = Mix(float3(0.010f, 0.009f, 0.008f), float3(0.050f, 0.040f, 0.032f), Ease(0.5f, 0.75f, Fine));
		}
		Out = Mix(Out, Bare, 0.85f * Burnt);
		// Soot over it all, thinner where the fire was hottest.
		float Thick = saturate(Met.x * (0.72f + 0.85f * Broad) + 0.25f * Met.x * (Fine - 0.5f)) * (1.0f - 0.30f * Burnt);
		// (burnt out: hardly any paint or plank shows through it)
		Out = Mix(Out, Under(Out * 0.6f, float3(0.0105f, 0.0098f, 0.0090f)), max(0.94f * Thick, (0.93f + 0.06f * Broad) * saturate(Met.y - 1.0f)));
		// What flew off it: nicks and small holes about it, bright or black, each with a rusty lip.
		float Cell = 0.42f;
		float Cx = floor(Along / Cell);
		float Cz = floor((At.z + 0.9f * At.y) / Cell);
		if (Of(Cx, Cz, 117.0f) < 0.30f * Met.x * Seen(0.10f, Pixel))
		{
			float Dx = Along - (Cx + 0.25f + 0.5f * Of(Cx, Cz, 118.0f)) * Cell;
			float Dz = At.z + 0.9f * At.y - (Cz + 0.25f + 0.5f * Of(Cx, Cz, 119.0f)) * Cell;
			float R = length(float3(Dx, Dz, 0.0f)) / (0.018f + 0.050f * Of(Cx, Cz, 120.0f));
			Out = Mix(Out, float3(0.046f, 0.024f, 0.014f), 0.7f * Ease(2.2f, 1.0f, R));
			Out = Mix(Out, float3(0.004f, 0.004f, 0.004f), Ease(1.0f, 0.75f, R));
		}
		// The torn edge, bent plate that shows its bare metal in places (a deck's raw wood), and the dark inside her, a deck's
		// or a frame's end across it here and there.
		float Lip = Ease(0.15f, 0.0f, Met.z) * Ease(0.35f, 0.70f, Fine + 0.25f * (Broad - 0.5f));
		Out = Mix(Out, bWood ? float3(0.150f, 0.096f, 0.052f) : float3(0.150f, 0.140f, 0.130f), 0.75f * Lip * Seen(0.1f, Pixel));
		float In = Ease(0.5f * max(Pixel, 0.03f), -0.5f * max(Pixel, 0.03f), Met.z);
		float Beam = max(Line(abs(Part(At.z / 2.45f + 0.5f) - 0.5f) * 2.45f, 0.10f, Pixel) * Ease(0.6f, 0.3f, abs(Face.z)), 0.6f * Line(abs(Part(Along / 1.35f + 0.5f) - 0.5f) * 1.35f, 0.07f, Pixel));
		float3 Inside = Three(0.0035f + 0.020f * Beam * Ease(-2.2f, -0.15f, Met.z));
		Out = Mix(Out, Inside, In);
		float Dull = saturate(max(Thick, max(Burnt, In)));
		Finish = float3(lerp(Was.x, 0.90f, Dull), lerp(Was.y, 0.12f, Dull) * (1.0f - In), 0.0f);
		return Out;
	}
};
