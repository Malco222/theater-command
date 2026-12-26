// THE SEA'S LIGHT ON THE SHIPS, ON THE CHIP (the row "shipsealight"; the owner, 25 December 2026: "should we make the boats metal
// more detailed?"): the third text that the material M_ShipSteel's Custom node holds (Tools/build_content.py, build_ship_steel),
// after Battle/ShipPlateInk.inl's. The cloud's picture makers and test (Tools/ship_plate) compile it as C++ through the same
// stand-ins, so it keeps to the common part of C++ and HLSL as those do.
//
// Two things the water does to a clean steel side. It throws the sun back up at her, broken by the waves into a web of light
// that wanders over her plates, under her overhangs and up her bow, and gives everything that looks down on it a little of its
// own colour. And it keeps her wet along the waterline, higher at the bow, where her paint turns dark and glossy under a
// ragged edge. No rust and no dirt (his pick of 24 December, "Keep the clean paint").
//
// Places are metres in her own frame at rest: x toward her bow, y to starboard, z up from her waterline. Fine: how many metres of
// her a point of the picture covers. All of it is gone by the size at which her middle form takes over, so nothing jumps there.
struct ShipSeaFns
{
	float Part(float X) { return X - floor(X); }
	float Ease(float A, float B, float X)
	{
		float T = saturate((X - A) / (B - A));
		return T * T * (3.0f - 2.0f * T);
	}
	/** Chance, the same each time: a number from 0 to 1 for a cell. */
	float Of(float X, float Y, float Salt)
	{
		float Px = Part(X * 0.1031f);
		float Py = Part(Y * 0.1030f);
		float Pz = Part((X + Salt * 7.0f) * 0.0973f);
		float D = Px * (Py + 33.33f) + Py * (Pz + 33.33f) + Pz * (Px + 33.33f);
		return Part((Px + D + Py + D) * (Pz + D) + Salt * 0.381966f);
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
	/** How near a hull stands to being near enough for any of it: 1 close by, 0 from a third of a metre to a point of the picture. */
	float Near(float Fine) { return Ease(0.30f, 0.12f, Fine); }

	/**
	 * The web of light that waves throw on what stands Way metres off along the light's way: each wave gathers the light like a
	 * lens, so the light stands thickest where the sheet of it folds. X and Y: where on the water it came from. Seven waves of
	 * one to nine metres, each going at the pace the sea gives its length; a short one gathers it near by and is only a blur
	 * further on, so the web is fine along her waterline and broad under her bridge. Fine as everywhere. Its mean is 1.
	 */
	float Web(float X, float Y, float Way, float Now, float Fine)
	{
		float Ax = 0.980f;
		float Ay = 0.199f;
		float Wave = 5.712f; // (radians a metre: 1.1 m from crest to crest)
		float Sent[7];
		float At[7];
		float Move = 0.0f;
		float Moves = 0.0f;
		for (int K = 0; K < 7; ++K)
		{
			float Bends = 0.06f * Way * Wave;
			float Blurs = Bends * Bends * 0.148f;
			Sent[K] = Bends / (1.0f + 2.0f * Bends) / (1.0f + Blurs * Blurs) * Ease(0.62f, 0.22f, Fine * Wave * 0.159f);
			At[K] = 1.7f * float(K) - sqrt(9.81f * Wave) * Now;
			float Side = Sent[K] / Wave * cos(Wave * (Ax * X + Ay * Y) + At[K]);
			Move = Move + Ax * Side;
			Moves = Moves + Ay * Side;
			float Next = -0.737394f * Ax - 0.675463f * Ay; // (the next one 2.4 radians round)
			Ay = 0.675463f * Ax - 0.737394f * Ay;
			Ax = Next;
			Wave = Wave * 0.70450f;
		}
		Ax = 0.980f;
		Ay = 0.199f;
		Wave = 5.712f;
		float Xx = 1.0f;
		float Yy = 1.0f;
		float Xy = 0.0f;
		for (int J = 0; J < 7; ++J)
		{
			float Bend = Sent[J] * sin(Wave * (Ax * (X - Move) + Ay * (Y - Moves)) + At[J]);
			Xx = Xx - Ax * Ax * Bend;
			Yy = Yy - Ay * Ay * Bend;
			Xy = Xy + Ax * Ay * Bend;
			float Next = -0.737394f * Ax - 0.675463f * Ay;
			Ay = 0.675463f * Ax - 0.737394f * Ay;
			Ax = Next;
			Wave = Wave * 0.70450f;
		}
		return 1.29f / (abs(Xx * Yy - Xy * Xy) + 0.30f);
	}

	/**
	 * How much of the sun that the water throws back falls on a point: 1 on a side square to it, over her whole light side the
	 * web's own mean. Sun: toward the sun, in her frame. HalfBeam and Deck: half her beam, and how high her deck stands
	 * amidships; what stands inboard sees only the light that clears her deck's edge.
	 */
	float Thrown(float3 At, float3 Face, float3 Sun, float Kind, float HalfBeam, float Deck, float Now, float Fine)
	{
		float Up = max(Sun.z, 0.08f);
		float On = saturate(Face.x * Sun.x + Face.y * Sun.y - Face.z * Sun.z);
		float High = max(At.z, 0.0f);
		if (On <= 0.0f || At.z < -0.4f)
		{
			return 0.0f;
		}
		bool bHull = Kind > 0.5f && (Kind < 1.5f || (Kind > 4.5f && Kind < 6.5f));
		float Inboard = HalfBeam - abs(At.y);
		// (the light comes in over her deck's edge as steeply as the sun stands, aslant where the sun is ahead or astern)
		float Clears = High - Deck - Inboard * Up / max(abs(Sun.y), 0.30f);
		float Open = bHull ? 1.0f : max(Ease(-0.6f, 1.6f, Clears), Ease(1.4f, 0.4f, Inboard));
		// (none of it clears her deck's edge there)
		if (Open <= 0.0f)
		{
			return 0.0f;
		}
		// (where on the water it came from: the web is the water's, so it climbs her side drawn out along the sun's own way)
		float Way = High / Up;
		float X = At.x + Sun.x * Way;
		float Y = At.y + Sun.y * Way;
		return On * Open * Web(X, Y, Way + 0.3f, Now, Fine) * (0.35f + 0.65f * Ease(30.0f, 4.0f, High));
	}

	/** How much of the open sea's own light a point sees: most on what looks down at it from her side, little over her deck. */
	float Glows(float3 At, float3 Face, float Kind, float HalfBeam, float Deck)
	{
		float Inboard = HalfBeam - abs(At.y);
		float Open = max(Ease(Deck + 1.0f, Deck - 1.0f, At.z), Ease(5.0f, 0.5f, Inboard));
		return At.z < -0.4f || Kind < 0.5f ? 0.0f : (0.5f - 0.5f * Face.z) * Open;
	}

	/**
	 * How wet a point of her side is. Bow: 0 amidships, 1 at her stem, where the wave she pushes throws it up her side. The
	 * waves have left its edge in long laps, and it moves slowly, as one lap dries and the next comes.
	 */
	float Wet(float3 At, float Kind, float HalfLong, float Now, float Fine)
	{
		bool bHull = Kind > 0.5f && (Kind < 1.5f || (Kind > 4.5f && Kind < 6.5f));
		float Fore = saturate(At.x / max(HalfLong, 1.0f));
		float Low = lerp(0.6f, 1.0f, saturate((HalfLong - 45.0f) / 60.0f));
		// (a wet film that thins out upward over two hands' breadth, not a line)
		float Film = max(0.22f, 1.5f * Fine);
		// (no wet stands over this: Laps below comes to 0.62 + 0.50 + 0.34 = 1.46 at the most, and Edge to this with it; a centimetre
		// more, for the rounding. Whoever changes those three numbers, the 0.72, the 0.95, the 0.5 or the 2.2 changes them here too:
		// Tools/ship_plate/same_sea.sh says if it was forgotten. Asked before the laps, since they are most of what this costs and
		// all but the lowest part of a ship is dry)
		if (!bHull || At.z >= (0.72f + 0.95f * 1.46f) * Low + 2.2f * Fore * Fore * Fore * (0.5f + 1.46f) + Film + 0.01f)
		{
			return 0.0f;
		}
		float Side = At.y > 0.0f ? 40.0f : 0.0f;
		float Laps = 0.62f * Noise(At.x / 7.3f + 0.05f * Now, Side, 21.0f) + 0.50f * Noise(At.x / 1.9f - 0.10f * Now, Side, 22.0f) + 0.34f * Noise(At.x / 0.43f, Side + 0.12f * Now, 23.0f);
		float Edge = (0.72f + 0.95f * Laps) * Low + 2.2f * Fore * Fore * Fore * (0.5f + Laps);
		return Ease(Edge + Film, Edge - 1.6f * Film, At.z);
	}

	/** Her paint as the water leaves it. Finish: x roughness, y specular, changed with it. */
	float3 Soaked(float3 Paint, float Wetness, float3 Dry, SG_OUT(float3) Finish)
	{
		Finish = float3(lerp(Dry.x, 0.19f, Wetness), lerp(Dry.y, 0.5f, Wetness), Dry.z);
		return Paint * lerp(1.0f, 0.66f, Wetness);
	}
};
