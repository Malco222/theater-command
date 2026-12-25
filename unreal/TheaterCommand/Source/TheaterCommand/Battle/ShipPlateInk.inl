// THE SHIPS' PLATING ON THE CHIP (the owner, 25 December 2026: "should we make the boats metal more detailed?"): the second text
// that the material M_ShipSteel's Custom node holds (Tools/build_content.py, build_ship_steel), after Battle/ShipGritInk.inl's
// and before the marks of her hits, which lie on top of it. The cloud's picture makers and test (Tools/ship_plate) compile it
// as C++ through the same stand-ins, so it keeps to the common part of C++ and HLSL as that one does.
//
// Clean paint (his pick of 24 December, "Keep the clean paint"): no rust, dirt, salt or planks here, only how a hull is built.
// Her plates are laid in strakes that lap over each other, or are welded edge to edge; they are riveted along their laps and
// to every frame; between the frames they are a little dished, as real plating is, so the light breaks over her side in
// panels where it used to lie on it in one even sheet; and each took its paint and its gloss a little differently.
//
// Places are metres in her own frame at rest: x toward her bow, y to starboard, z up from her waterline. Foot: how many metres
// of her a point of the picture covers along each of those three. Whatever is finer than that fades to its own mean, so
// nothing shimmers; past Far all of it is gone, and a ship out there costs one question.
struct ShipPlateFns
{
	float Part(float X) { return X - floor(X); }
	float Ease(float A, float B, float X)
	{
		float T = saturate((X - A) / (B - A));
		return T * T * (3.0f - 2.0f * T);
	}
	/** 1 where a mark Size metres across is wider than two points of the picture, 0 where it is under two thirds of one. */
	float Seen(float Size, float Pixel) { return saturate((Size / max(Pixel, 1e-5f) - 0.65f) * 0.75f); }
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
	/** A line at Gap metres from its middle, Wide across: 1 on it; far off, the share of a point it fills. */
	float Line(float Gap, float Wide, float Pixel)
	{
		float Half = 0.5f * max(Wide, Pixel);
		return saturate((Half - abs(Gap)) / max(0.5f * Pixel, 0.15f * Wide) + 0.5f) * Wide / max(Wide, Pixel);
	}
	/** How far X lies from the nearest of the places a Step apart, with its sign. */
	float Off(float X, float Step) { return (Part(X / Step + 0.5f) - 0.5f) * Step; }
	/** One rivet's head, U and V metres from its middle: x and y the lean of its dome, z how much of the ring of shade round it. */
	float3 Head(float U, float V, float Round)
	{
		float D = sqrt(U * U + V * V) / Round;
		float On = Ease(1.12f, 0.88f, D);
		return float3(U / Round * On, V / Round * On, Ease(1.9f, 1.05f, D) * Ease(0.8f, 1.1f, D));
	}

	/**
	 * Her plating at a point. Face: the way it faces, in her frame. Kind: what it is painted as (Battle/ShipGritCore.h's list).
	 * Piece: 0 her hull and all that is fast to it, else one of her turrets. Much: how much of it is laid (0 to 1). Welded: how
	 * wholly she is (0: riveted). HalfLong: half her length. Bow: how much taller her side stands there than amidships. Then how
	 * high the strakes of her hull are and what share of one lies under her waterline, and the same of her upper works, so set
	 * for each ship that no lap runs through a row of her portholes (Battle/ShipPlateCore.h).
	 * Out: the colour; Finish: x roughness, y specular, z none; Lean: what her facing leans by.
	 */
	float3 Plated(float3 At, float3 Face, float3 Foot, float3 Paint, float Kind, float Piece, float Her, float Much, float Welded, float HalfLong, float Bow,
		float HullHigh, float HullLift, float UpperHigh, float UpperLift, SG_OUT(float3) Finish, SG_OUT(float3) Lean)
	{
		Finish = float3(0.55f, 0.4f, 0.0f);
		Lean = float3(0.0f, 0.0f, 0.0f);
		float Coarse = max(Foot.x, max(Foot.y, Foot.z));
		float Near = Much * Ease(1.5f, 0.6f, Coarse);
		bool bWood = (Kind > 3.5f && Kind < 4.5f) || Kind > 7.5f;
		if (Kind < 0.5f || bWood || Near <= 0.0f)
		{
			return Paint;
		}
		float3 Out = Paint;
		if (Kind > 6.5f)
		{
			// Bare or blacked steel, her guns' barrels most of all: smooth, so it shines where paint only glows.
			Finish = float3(lerp(0.55f, 0.36f, Near), lerp(0.4f, 0.8f, Near), 0.0f);
			return Out;
		}
		bool bHull = Kind < 1.5f || Kind > 4.5f;
		bool bHouse = Piece > 0.5f; // (a turret: thick armour in few plates)
		float Riveted = 1.0f - Welded;
		float Upright = abs(Face.z);
		float Wall = Ease(0.82f, 0.60f, Upright) * Near;
		if (Wall > 0.0f && !(Kind > 2.5f && Kind < 3.5f))
		{
			float Fx = abs(Face.x);
			float Fy = abs(Face.y);
			bool bEnd = Fx > Fy;
			float Along = (bEnd ? At.y + 300.0f : At.x) + Her * 37.0f;
			float FootA = bEnd ? Foot.y : Foot.x;
			float FootZ = Foot.z;
			float FootM = max(FootA, FootZ);
			// (upright joints only where the wall is not turning from one side to the other: there they would lie aslant)
			float Straight = Ease(0.03f, 0.25f, abs(Fx - Fy));
			// Her strakes: as high as her size asks, drawn apart toward the bow, where her side rises and they fan out.
			float Large = saturate((HalfLong - 45.0f) / 75.0f);
			float High = bHull ? HullHigh : (bHouse ? 60.0f : UpperHigh);
			float Long = bHull ? lerp(5.6f, 8.4f, Large) : (bHouse ? 3.3f : 3.1f);
			float To = bHull ? saturate(At.x / max(HalfLong, 1.0f)) : 0.0f;
			float Fan = 1.0f + Bow * To * To;
			float S = At.z / (High * Fan) + (bHull ? HullLift : (bHouse ? 0.17f : UpperLift));
			float Strake = floor(S);
			float In = S - Strake; // (0 at a plate's lower edge, 1 at its upper)
			float Edge = floor(S + 0.5f);
			float D = (S - Edge) * High * Fan; // (metres above the nearest lap)
			float C = Along / Long + Of(Strake, 3.0f, 11.0f + Her);
			float Plate = floor(C);
			float B = (C - floor(C + 0.5f)) * Long; // (metres past the nearest butt)
			float ToneA = Of(Plate, Strake, 12.0f + Her);
			float ToneB = Part(ToneA * 43.7f);
			float ToneC = Part(ToneA * 91.3f);
			float Whole = Seen(0.9f * High, FootM);

			// Each plate hangs a little its own way and took the paint a little its own way.
			Out = Out * (1.0f + Wall * Whole * 0.060f * (ToneA - 0.5f));
			float LeanA = 0.030f * Whole * (ToneB - 0.5f);
			float LeanZ = 0.034f * Whole * (ToneC - 0.5f);
			float Rough = lerp(bHull ? 0.46f : 0.50f, bHull ? 0.38f : 0.42f, ToneB * Whole);

			// Dished between her frames, more in one place than in another, and deeper the thinner she is built; held flat along
			// its laps.
			float Frame = bHull ? 0.76f : 0.62f;
			float Worked = Noise(Along * 0.31f, S * 1.7f, 14.0f + Her);
			float Bay = Of(floor(Along / Frame), Strake, 15.0f + Her);
			Bay = 0.08f + 0.92f * Bay * Bay; // (most bays nearly flat, one here and there well dished: evenly dished, she looks corrugated)
			float Deep = Bay * (bHouse ? 0.0f : (bHull ? 0.062f : 0.036f)) * (0.20f + 1.10f * Worked) * (1.0f + 0.25f * Welded) * lerp(1.4f, 1.0f, Large);
			float Held = saturate(4.4f * In * (1.0f - In));
			float FrameSeen = Seen(0.6f * Frame, FootA) * lerp(1.0f, 0.45f, saturate(FootA / 0.07f)); // (fainter once the rivets are gone: stripes alone look like corrugated iron)
			LeanA = LeanA + Deep * Held * FrameSeen * sin(6.2832f * Along / Frame);
			LeanZ = LeanZ + (bHouse ? 0.0f : 0.7f * Deep * Seen(0.5f * High, FootZ) * sin(6.2832f * In));
			// (seen from too far to tell the dishes apart, they still scatter the light)
			Rough = Rough + 0.07f * (1.0f - FrameSeen);

			// The laps. Every second strake lies outside its neighbours: its lower edge hangs over and throws a line of shade,
			// its upper edge is a ledge that catches the sky.
			float Over = Part(0.5f * Edge) < 0.25f ? 1.0f : -1.0f; // (1: the plate above is the outer one)
			float Lap = Line(D, 0.045f, FootZ);
			LeanZ = LeanZ - 0.85f * Over * Lap * Riveted;
			float Shade = Riveted * (Over > 0.0f ? 0.42f * Line(D + 0.045f, 0.075f, FootZ) : 0.10f * Lap);
			// A weld in its place: a low bead, with a hair of shade along each foot.
			float Bead = Welded * Seen(0.030f, FootZ) * Ease(0.022f, 0.012f, abs(D));
			LeanZ = LeanZ + 0.55f * Bead * clamp(D / 0.014f, -1.0f, 1.0f);
			Shade = Shade + 0.24f * Welded * Line(D, 0.042f, FootZ);
			// The butts, where one plate of a strake ends against the next.
			float ButtLine = Line(B, bHouse ? 0.022f : 0.016f, FootA) * Straight;
			Shade = Shade + ButtLine * lerp(0.50f, 0.34f, Welded);
			float ButtBead = Welded * Straight * Seen(0.030f, FootA) * Ease(0.022f, 0.012f, abs(B));
			LeanA = LeanA + 0.55f * ButtBead * clamp(B / 0.014f, -1.0f, 1.0f);

			// The rivets: two rows along a lap, two each side of a butt, one down every frame.
			float Rivets = Riveted * Seen(0.036f, FootM);
			if (Rivets > 0.0f && !bHouse)
			{
				float Up = At.z / Fan;
				float FromLap = D * Over;
				float RowV = FromLap < 0.085f ? FromLap - 0.050f : FromLap - 0.120f;
				float3 One = Head(Off(Along + (FromLap < 0.085f ? 0.0f : 0.055f), 0.110f), RowV, 0.017f);
				float Side = abs(B);
				float RowU = Side < 0.085f ? Side - 0.050f : Side - 0.120f;
				float3 Two = Head(RowU * (B < 0.0f ? -1.0f : 1.0f), Off(Up, 0.110f), 0.017f) * Straight;
				float3 Three = Head(Off(Along + 0.38f, Frame), Off(Up, 0.150f), 0.015f) * (Straight * (abs(D) > 0.16f && Side > 0.16f ? 1.0f : 0.0f));
				LeanA = LeanA + 0.75f * Rivets * (One.x + Two.x + Three.x);
				LeanZ = LeanZ + 0.75f * Rivets * (One.y + Two.y + Three.y);
				Shade = Shade + 0.34f * Rivets * max(One.z, max(Two.z, Three.z));
			}
			if (bHouse)
			{
				// (a turret's armour is held by bolts, as big as a fist on a battleship's, set flush: a ring each, along its joints)
				float Round = lerp(0.016f, 0.040f, Large);
				float3 Bolt = Head((abs(B) - 3.2f * Round) * (B < 0.0f ? -1.0f : 1.0f), Off(At.z, 8.0f * Round), Round) * (Straight * Seen(2.0f * Round, FootM));
				Shade = Shade + 0.30f * Bolt.z;
				LeanA = LeanA + 0.15f * Bolt.x;
				LeanZ = LeanZ + 0.15f * Bolt.y;
			}
			Out = Out * (1.0f - min(max(Shade, 0.0f), 0.62f) * Wall); // (where joints cross, shade upon shade is still paint in shade)
			Lean = bEnd ? float3(0.0f, LeanA, LeanZ) : float3(LeanA, 0.0f, LeanZ);
			Lean = Lean * Wall;
			Finish = float3(lerp(0.55f, Kind > 4.5f ? Rough - 0.06f : Rough, Wall), lerp(0.4f, 0.5f, Wall), 0.0f);
		}
		float Floor = Ease(0.80f, 0.94f, Face.z) * Near;
		if (Floor > 0.0f)
		{
			// A steel deck, or the roof of a house: plates laid along her, their joints and rivets, each with its own gloss.
			float FootM = max(Foot.x, Foot.y);
			float Broad = 1.72f;
			float Long = 5.6f;
			float Row = floor(At.y / Broad);
			float C = At.x / Long + Of(Row, 7.0f, 61.0f + Her);
			float ToneA = Of(floor(C), Row, 62.0f + Her);
			float ToneB = Part(ToneA * 43.7f);
			float ToneC = Part(ToneA * 91.3f);
			float Whole = Seen(0.9f * Broad, FootM);
			float D = Off(At.y, Broad);
			float B = (C - floor(C + 0.5f)) * Long;
			float Shade = lerp(0.42f, 0.26f, Welded) * max(Line(D, 0.024f, Foot.y), Line(B, 0.018f, Foot.x));
			float LeanX = 0.020f * Whole * (ToneB - 0.5f);
			float LeanY = 0.020f * Whole * (ToneC - 0.5f) + 0.30f * Line(D, 0.040f, Foot.y) * Riveted;
			float Rivets = Riveted * Seen(0.034f, FootM);
			if (Rivets > 0.0f)
			{
				float3 One = Head(Off(At.x, 0.115f), abs(D) - 0.055f, 0.016f);
				float3 Two = Head(abs(B) - 0.055f, Off(At.y, 0.115f), 0.016f);
				LeanX = LeanX + 0.6f * Rivets * (One.x + Two.x);
				LeanY = LeanY + 0.6f * Rivets * (One.y + Two.y);
				Shade = Shade + 0.28f * Rivets * max(One.z, Two.z);
			}
			Out = Out * (1.0f + Floor * (0.085f * Whole * (ToneA - 0.5f) - min(max(Shade, 0.0f), 0.62f)));
			Lean = Lean + float3(LeanX, LeanY, 0.0f) * Floor;
			Finish = float3(lerp(Finish.x, lerp(0.66f, 0.50f, ToneB * Whole), Floor), lerp(Finish.y, 0.45f, Floor), 0.0f);
		}
		return Out;
	}
};
