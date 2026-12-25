#pragma once

#include <vector>

/**
 * ---- (release 2, tc.Map.NamesUnder; the fault M7 of the MacBook Air's pictures of 25 December 2026: POLAND lettered across
 * the flags of its armies, Bohemia across an army's men)
 *
 * The names on the campaign map are painted by the screen, over everything the table shows. A name belongs on the ground,
 * and an army's flag stands on it: so a letter is drawn only where no flag is in front of it. The screen can only cut a
 * picture to upright boxes, so what is left of a letter's box round the flags is said in boxes here. No engine in it: its
 * cloud test is Tools/map_names.
 */
namespace TheaterMapLetters
{
	/** A box on the screen: Top is above Bottom, and so the smaller number. */
	struct FBox
	{
		double Left = 0.0, Top = 0.0, Right = 0.0, Bottom = 0.0;
		bool Meets(const FBox& Other) const { return Left < Other.Right && Other.Left < Right && Top < Other.Bottom && Other.Top < Bottom; }
	};

	/** What is left of Room where the boxes of Over lie on it: boxes edge to edge, none over another. What is thinner than Least is left out. */
	inline void LeftOf(const FBox& Room, const std::vector<FBox>& Over, double Least, std::vector<FBox>& Out)
	{
		Out.assign(1, Room);
		std::vector<FBox> Next;
		for (const FBox& Flag : Over)
		{
			Next.clear();
			for (const FBox& Piece : Out)
			{
				if (!Piece.Meets(Flag))
				{
					Next.push_back(Piece);
					continue;
				}
				// (the strips over and under the flag as broad as the piece, then what is left of it and right of it between them)
				const double Top = Flag.Top > Piece.Top ? Flag.Top : Piece.Top, Bottom = Flag.Bottom < Piece.Bottom ? Flag.Bottom : Piece.Bottom;
				for (const FBox& Part : { FBox{ Piece.Left, Piece.Top, Piece.Right, Top }, FBox{ Piece.Left, Bottom, Piece.Right, Piece.Bottom }, FBox{ Piece.Left, Top, Flag.Left, Bottom }, FBox{ Flag.Right, Top, Piece.Right, Bottom } })
				{
					if (Part.Right - Part.Left > Least && Part.Bottom - Part.Top > Least)
					{
						Next.push_back(Part);
					}
				}
			}
			Out.swap(Next);
		}
	}
}
