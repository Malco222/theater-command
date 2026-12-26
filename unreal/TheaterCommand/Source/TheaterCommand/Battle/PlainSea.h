#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

/**
 * The battles' sea without the paint that never shows (waste, 26 December 2026; tc.Speed.PlainSea, 0 as it comes). Plain
 * C++, no engine: AirStage.cpp lays it, Tools/plain_sea tests it.
 *
 * On the Mac's logs of 24 December Pearl Harbor is the least smooth of the air battles, some 16 ms on the graphics chip
 * against 13 to 14.9 over land. What differs is the water: M_StageSea is one paint for every battle, and the chip works out
 * all of it at every point of the sea, wherever the sea is:
 *   - the sky it mirrors, which every air battle tells to do nothing ("SkyReflect" 0);
 *   - the whitecaps, which their own fade leaves none of past 10 km; from a raid's eye, 4 km up, that is most of the water;
 *   - the shore, its surf, reef and harbour, which a sea with no land in it has none of (a fleet action, Midway).
 * Tools/build_content.py makes five forms of the same sea, each without the parts that come to nothing where it is laid,
 * and nothing else changed (Tools/plain_sea/paint_test.py: the same picture to one part in a million million):
 *   M_PlainSeaAir       an air battle, land in the stage;        M_PlainSeaAirFar      the same, past the whitecaps' fade;
 *   M_PlainSeaAirOpen   an air battle over open sea;             M_PlainSeaAirOpenFar  the same, past the fade;
 *   M_PlainSeaFleet     a fleet action (its eye is low, and little of its sea lies past the fade: no far form).
 *
 * Which water is past the fade changes as the eye moves. So for an air battle the sea is laid in 196 blocks, not in one
 * piece, and each picture asks of each block whether every point of it that the picture can hold is past the fade: if so it
 * takes the far form. The blocks are the same squares and strips, cut where squares meet, so no point of the water moves.
 */
namespace PlainSea
{
	/** The stage's sea (AAirStage::BuildSea), in metres from its middle: a grid of squares to Inner each way, and plain water
	 * from there to Far. A block of the grid is Block a side; the water round it is cut on the same lines. */
	constexpr double Inner = 24000.0, Cell = 250.0, Far = 200000.0, Block = 4000.0;

	/** One of the forms, or the whole paint where none fits. */
	struct Form
	{
		const char* Near = nullptr;
		const char* Beyond = nullptr; // (past the fade; none: the near one there too)
	};

	/** bMirrors: the sea mirrors the sky ("SkyReflect" over 0). bShored: a shore's picture is laid over it. */
	inline Form FormOf(bool bMirrors, bool bShored)
	{
		if (bMirrors)
		{
			return bShored ? Form() : Form{ "M_PlainSeaFleet", nullptr };
		}
		return bShored ? Form{ "M_PlainSeaAir", "M_PlainSeaAirFar" } : Form{ "M_PlainSeaAirOpen", "M_PlainSeaAirOpenFar" };
	}

	/** A block of the sea: where it lies (metres from the middle), and the grid's squares it is made of, Many a side from
	 * column Col and row Row on; Many 0: one plain strip of the water round the grid. */
	struct Piece
	{
		double West = 0.0, South = 0.0, East = 0.0, North = 0.0;
		int Col = 0, Row = 0, Many = 0;
	};

	/** The sea cut into its blocks. */
	inline std::vector<Piece> Cut()
	{
		std::vector<double> Lines{ -Far };
		const int Blocks = static_cast<int>(std::lround(2.0 * Inner / Block)), Many = static_cast<int>(std::lround(Block / Cell));
		for (int K = 0; K <= Blocks; ++K)
		{
			Lines.push_back(-Inner + K * Block);
		}
		Lines.push_back(Far);
		std::vector<Piece> Out;
		const int Last = static_cast<int>(Lines.size()) - 2;
		for (int R = 0; R <= Last; ++R)
		{
			for (int C = 0; C <= Last; ++C)
			{
				Piece One;
				One.West = Lines[static_cast<std::size_t>(C)];
				One.East = Lines[static_cast<std::size_t>(C) + 1];
				One.South = Lines[static_cast<std::size_t>(R)];
				One.North = Lines[static_cast<std::size_t>(R) + 1];
				if (R > 0 && R < Last && C > 0 && C < Last)
				{
					One.Col = (C - 1) * Many;
					One.Row = (R - 1) * Many;
					One.Many = Many;
				}
				Out.push_back(One);
			}
		}
		return Out;
	}

	/** Where the whitecaps are over, by the paint's own numbers (as it has them, in the world's units, along the way the
	 * camera looks): none are left past their fade, nor past where the near eye's own form of them has gone over into specks. A
	 * thousandth beyond, for the chip's rounding. */
	inline double FadeEnd(double FadeFrom, double FadeSpan, double Near, double Span)
	{
		return std::max(FadeFrom + std::max(FadeSpan, 0.0), Near + std::max(Span, 0.0)) * 1.001;
	}

	/** How far off in a straight line a point must be to lie past End along the way the camera looks, wherever in the picture it
	 * stands: farthest in the corners. LensDegrees across a picture of Aspect (wide over high); Unreal keeps either the lens's
	 * width or its height as a window changes, so the wider of the two is taken each way. */
	inline double Reach(double End, double LensDegrees, double Aspect)
	{
		constexpr double Usual = 16.0 / 9.0;
		const double Half = std::tan(std::clamp(LensDegrees, 1.0, 170.0) * (3.14159265358979323846 / 360.0));
		const double Wide = std::clamp(Aspect, 0.1, 10.0);
		const double Across = Half * std::max(1.0, Wide / Usual), Up = Half * std::max(1.0 / Wide, 1.0 / Usual);
		return End * std::sqrt(1.0 + Across * Across + Up * Up);
	}

	/** How far the nearest point of a block lies from an eye X, Y metres from the sea's middle and Z metres over the water. */
	inline double Off(const Piece& Of, double X, double Y, double Z)
	{
		const double Dx = std::max({ Of.West - X, 0.0, X - Of.East }), Dy = std::max({ Of.South - Y, 0.0, Y - Of.North });
		return std::sqrt(Dx * Dx + Dy * Dy + Z * Z);
	}

	/** Whether a block Distance off takes the far form, the eye's Reach as above: at once near again when a point of it may come
	 * within reach, far only a little beyond it, so that no block goes to and fro. */
	constexpr double Beyond = 1.03;
	inline bool IsFar(double Distance, double Reaches, bool bWasFar)
	{
		return Distance >= Reaches * (bWasFar ? 1.0 : Beyond);
	}
}
