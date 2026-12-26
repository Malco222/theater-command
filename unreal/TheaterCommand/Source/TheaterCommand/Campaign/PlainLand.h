#pragma once

/**
 * The campaign map's land without the paint that never shows (waste, 26 December 2026; tc.Speed.PlainLand, 0 as it comes).
 * Plain C++, no engine: CampaignPlainLand.cpp lays it, Tools/plain_land tests it.
 *
 * M_Land is the heaviest paint in the game, and it covers the whole campaign map: 801 sums and 28 pictures read for every
 * point of land the picture shows, wherever it is. Most of that is for one part of the world and comes to nothing in the
 * others, and a paint works out all of itself whether it comes to nothing or not:
 *   - the New World's square fields, their crops, roads and furrows: over Germany as over Kansas;
 *   - straw and paddocks beside the ground of a country with a blue colour, which the film look never lays;
 *   - the rivers painted into the land beyond Europe: Europe's are ribbons of their own;
 *   - the tropics' and the northern forest's canopy, the shake in the coarse sheet's shading, the plots' light edges.
 * Tools/build_content.py makes three more paints out of the same builder, each without the parts that come to nothing on the
 * ground it is laid on and with nothing else changed (Tools/plain_paint.py; Tools/plain_land/paint_test.py: the same picture
 * to the last bit):
 *   M_PlainLandHome    Europe's own sheet, with the picture of farmland (tc.Map.TrueFields):  251 sums, 20 pictures;
 *   M_PlainLandPlots   a sheet beyond Europe with no square field on it:                      563 sums, 24 pictures;
 *   M_PlainLandWide    any sheet:                                                             690 sums, 27 pictures.
 * Which fits is told by the pictures that were painted for the sheet, below. What Tools/build_content.py (PLAIN_LANDS) takes
 * for known of them is just what is asked here: tests/speed-plain-land.test.ts holds the two together.
 */
namespace PlainLand
{
	enum class EForm
	{
		Whole, // M_Land
		Wide,
		Plots,
		Home,
	};

	inline const char* NameOf(EForm Form)
	{
		switch (Form)
		{
		case EForm::Wide: return "M_PlainLandWide";
		case EForm::Plots: return "M_PlainLandPlots";
		case EForm::Home: return "M_PlainLandHome";
		default: return "M_Land";
		}
	}

	/** The greatest boost of the wash (the alpha of the Relief picture) that is no mark of a blue country beyond Europe: the
	 * paint takes it for one from 0.45 of 255 up. (Smoothed between points it is never more than the greatest of them.) */
	constexpr int MostUnmarked = 114;

	/** The picture of the fields' lie (its colours in bytes, read at the nearest point): "no turn at all", red 255 and green 128,
	 * is what tells the paint to lay squares. It reads that as red over 254 with green under 129. */
	template <typename FPixel>
	bool HasSquares(const FPixel* Lie, int Count)
	{
		for (int Index = 0; Index < Count; ++Index)
		{
			if (Lie[Index].R > 254 && Lie[Index].G < 129)
			{
				return true;
			}
		}
		return false;
	}

	/** How far the nearest wood must stand from ground of another canopy for that canopy to show nowhere, in points of the
	 * pictures: a smaller copy of the ground's picture, seen from high up, blends a wood that far into the bare ground beside it. */
	constexpr int ClearOfWoods = 64;
	/** ...and how much such ground is looked at, one point after another, before the sheet is taken for one with other woods. */
	constexpr int MostOtherCanopy = 4096;

	/**
	 * Whether every wood of a sheet has Europe's canopy (the alpha of the fields' lie: 255). Ground with another canopy is let be
	 * where it bears no wood, and none stands near it: what a canopy looks like shows on woods alone. (The last row of Europe's own
	 * sheet is that: 254 points of the Sahara and of Sinai, where the climate table beyond Europe begins.) The ground picture's
	 * alpha is how wooded a point is.
	 */
	template <typename FPixel>
	bool HasEuropesCanopy(const FPixel* Lie, const FPixel* Ground, int Across, int Down)
	{
		int Others = 0;
		for (int J = 0; J < Down; ++J)
		{
			for (int I = 0; I < Across; ++I)
			{
				if (Lie[J * Across + I].A == 255)
				{
					continue;
				}
				if (++Others > MostOtherCanopy)
				{
					return false;
				}
				const int FirstRow = J > ClearOfWoods ? J - ClearOfWoods : 0, LastRow = J + ClearOfWoods < Down ? J + ClearOfWoods : Down - 1;
				const int First = I > ClearOfWoods ? I - ClearOfWoods : 0, Last = I + ClearOfWoods < Across ? I + ClearOfWoods : Across - 1;
				for (int Row = FirstRow; Row <= LastRow; ++Row)
				{
					for (int Column = First; Column <= Last; ++Column)
					{
						if (Ground[Row * Across + Column].A != 0)
						{
							return false;
						}
					}
				}
			}
		}
		return true;
	}

	/** Whether a blue country is marked anywhere on a sheet (the Relief picture's alpha). */
	template <typename FPixel>
	bool HasMark(const FPixel* Relief, int Count)
	{
		for (int Index = 0; Index < Count; ++Index)
		{
			if (Relief[Index].A > MostUnmarked)
			{
				return true;
			}
		}
		return false;
	}
}
