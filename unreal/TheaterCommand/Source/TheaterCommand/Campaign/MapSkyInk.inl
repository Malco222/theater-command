// THE WEATHER LAID OVER THE CAMPAIGN MAP, ON THE CHIP (ruling 127, the art director's weather-sky brief; Tools/build_content.py's
// sky_over, whose sums these are, in their order). The one text of the Custom node that the land, the sea, the woods, the towns and
// whatever else wears the sky hold, and that Tools/map_sky compiles as C++ to lay it beside the nodes it took the place of.
//
// Half the zones stand under a clear sky in a month, and no weather lies on the open sea, but every point of the map worked out the
// cloud, the lid, the mist, the puffs and the rain (105 sums, five pictures) and laid none of it on. Each part here stands behind an
// "if" that asks for the very case in which it comes to nothing: the picture is the same, and a point costs what lies over it. (Brian,
// 25 December 2026: "i dont want to compromise the graphics but finding ways to make it run smoother".) Whoever adds to the weather
// adds it behind its own "if".
//
// The common part of C++ and HLSL only: float to float4 by name (.x, no .xyz), plain functions, one struct. LT_READ reads a picture by
// slopes that are handed in, since the chip cannot take them behind an "if" from the points beside it; SK_BRANCH asks the chip to step
// over what is left out.
//   Cloud, Closed  how much of a cloudy and of a closed sky lies here (the "Sky" picture, soft at the zones' edges)
//   View    the sky view: 0 at rest
//   Rains   1 on the ground and the sea, 0 on what stands on them (no mist and no rain there)
//   At      where the point lies east and north, in whole turns: 327,600 of the world's units east (130 of the cloud's picture and 63
//           of the mist's) and 1,800 north (one of the cloud's, three of the mist's), so that a turn's end is not seen
//   Gx, Gy  how far the next point of the screen lies east and north of it, across and down, in the world's units
//   Travel  how far the cloud has drifted east
//   Screen, Pixel  where the point stands on the screen, 0 to 1, and one point's share of it across and down
struct MapSkyFns
{
	float2 Two(float X, float Y) { return float2(X, Y); }
	float3 By(float3 A, float3 B) { return float3(A.x * B.x, A.y * B.y, A.z * B.z); }
	float3 Mixed(float3 A, float3 B, float T) { return A + (B - A) * T; }
	/** A colour a share of the way to its own grey. */
	float3 Drained(float3 C, float Share)
	{
		float Grey = C.x * 0.3f + C.y * 0.59f + C.z * 0.11f;
		return Mixed(C, float3(Grey, Grey, Grey), Share);
	}
	/** The picture of shapes, laid Wide by High of the world's units, begun so far east and north, drifting east. */
	float4 Shapes(float2 At, float2 Gx, float2 Gy, float Travel, float Wide, float High, float East, float North, LT_TEXTURE(Weather))
	{
		return LT_READ(Weather, Two(At.x * (327600.0f / Wide) + (East - Travel) * (1.0f / Wide), At.y * (1800.0f / High) + North / High),
			Two(Gx.x * (1.0f / Wide), Gx.y * (1.0f / High)), Two(Gy.x * (1.0f / Wide), Gy.y * (1.0f / High)));
	}

	float3 Over(float3 C, float Cloud, float Closed, float View, float Rains, float2 At, float2 Gx, float2 Gy, float Travel, float2 Screen, float2 Pixel,
		float ShadeDim, float Drain, float3 Cast, float Dim, float3 Mist, float Mists, float Puffs, float3 Puff, float Sheets, float3 Sheet,
		float4 Tiles, float4 Fall, float3 RainInk, float Rain, LT_TEXTURE(Weather))
	{
		SK_BRANCH if (Cloud + Closed > 0.0f)
		{
			// The cloud's shapes: its shadows at rest, and how thick the sheet over a closed zone is in the sky view.
			float Shape = 0.0f;
			SK_BRANCH if (Cloud + Closed * View > 0.0f)
			{
				Shape = Shapes(At, Gx, Gy, Travel, 2520.0f, 1800.0f, 0.0f, 0.0f, SK_GIVEN(Weather)).x;
			}
			// Cloud, at rest: shadows about 75 km across; under one the ground is darker and a little drained.
			SK_BRANCH if (Cloud > 0.0f)
			{
				C = Mixed(C, Drained(C, 0.12f) * ShadeDim, Shape * Cloud);
			}
			// Closed, at rest: the lid, with thin flat bands of mist under it.
			SK_BRANCH if (Closed > 0.0f)
			{
				float3 Lid = By(Drained(C, Drain), Cast) * Dim;
				SK_BRANCH if (Rains * Mists > 0.0f)
				{
					Lid = Mixed(Lid, Mist, Shapes(At, Gx, Gy, Travel, 5200.0f, 600.0f, 300.0f, 170.0f, SK_GIVEN(Weather)).z * Mists);
				}
				C = Mixed(C, Lid, Closed);
			}
			// The sky view: puffs up and left of their shadows, a soft billow inside; over a closed zone one pale sheet, a little
			// thicker here and thinner there.
			SK_BRANCH if (View > 0.0f)
			{
				SK_BRANCH if (Cloud > 0.0f)
				{
					float4 Billow = Shapes(At, Gx, Gy, Travel, 2520.0f, 1800.0f, 45.0f, -45.0f, SK_GIVEN(Weather));
					C = Mixed(C, Puff, Billow.x * (Billow.y * 0.5f + 0.75f) * Puffs * (Cloud * View));
				}
				C = Mixed(C, Sheet, (Shape * 0.25f + 0.75f) * Sheets * (Closed * View));
			}
			// Rain, or snow in the winter months, under a closed sky: one layer across the screen.
			SK_BRANCH if (Rains * Closed > 0.0f)
			{
				float Drops = LT_READ(Weather, Two(Screen.x * Tiles.x + Fall.x, Screen.y * Tiles.y + Fall.y), Two(Pixel.x * Tiles.x, 0.0f), Two(0.0f, Pixel.y * Tiles.y)).w;
				C = Mixed(C, RainInk, Drops * (Closed * Rain));
			}
		}
		return C;
	}
};
