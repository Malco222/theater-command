#pragma once

// What both tests of Tools/map_runs look through: the campaign map's camera as the game places it (CampaignCameraPawn:
// 750 times 40 to the zoom away, 40 to 74 degrees down, 42 degrees wide), and the exact answer to whether a triangle is
// in its picture.

#include <cmath>
#include <vector>

namespace MapEye
{
	struct FSpot
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
	};
	inline FSpot operator-(const FSpot& A, const FSpot& B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
	inline double Dot(const FSpot& A, const FSpot& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }

	/** One edge of the picture: outside is where Dot(Way, Point) is more than Off. */
	struct FEdge
	{
		FSpot Way;
		double Off = 0.0;
	};
	struct FEye
	{
		FSpot At;
		std::vector<FEdge> Edges; // left, right, up, down, and behind the eye
	};

	/** The camera over LookX (north), LookY (east) at a zoom (0 the lowest, 1 the top). ShiftX, ShiftY: the picture moved
	 * by this share of its half width and half height, as Unreal shakes it by half a pixel. */
	inline FEye Over(double LookX, double LookY, double Zoom, double Heading, double ShiftX = 0.0, double ShiftY = 0.0)
	{
		const double Pi = 3.14159265358979323846;
		const double Far = 750.0 * std::pow(40.0, Zoom), Down = (40.0 + 34.0 * std::pow(Zoom, 0.85)) * Pi / 180.0;
		const FSpot Ahead{ std::cos(Down) * std::cos(Heading), std::cos(Down) * std::sin(Heading), -std::sin(Down) };
		const FSpot Right{ -std::sin(Heading), std::cos(Heading), 0.0 };
		const FSpot Up{ std::sin(Down) * std::cos(Heading), std::sin(Down) * std::sin(Heading), std::cos(Down) };
		FEye Out;
		Out.At = { LookX - Ahead.X * Far, LookY - Ahead.Y * Far, -Ahead.Z * Far };
		const double Wide = std::tan(21.0 * Pi / 180.0), High = Wide * 982.0 / 1512.0;
		// (a point at Ahead a, Right r, Up u from the eye is in the picture where r <= a * Wide * (1 + ShiftX), and so on)
		const auto Edge = [&Out, &Ahead](const FSpot& Side, double Sign, double Reach)
		{
			FEdge Next;
			Next.Way = { Side.X * Sign - Ahead.X * Reach, Side.Y * Sign - Ahead.Y * Reach, Side.Z * Sign - Ahead.Z * Reach };
			const double Long = std::sqrt(Dot(Next.Way, Next.Way));
			Next.Way = { Next.Way.X / Long, Next.Way.Y / Long, Next.Way.Z / Long };
			Next.Off = Dot(Next.Way, Out.At);
			Out.Edges.push_back(Next);
		};
		Edge(Right, 1.0, Wide * (1.0 + ShiftX));
		Edge(Right, -1.0, Wide * (1.0 - ShiftX));
		Edge(Up, 1.0, High * (1.0 + ShiftY));
		Edge(Up, -1.0, High * (1.0 - ShiftY));
		FEdge Behind;
		Behind.Way = { -Ahead.X, -Ahead.Y, -Ahead.Z };
		Behind.Off = Dot(Behind.Way, Out.At);
		Out.Edges.push_back(Behind);
		return Out;
	}

	/** Whether any of a triangle is in the picture, worked out exactly: the triangle cut off at each edge in turn. */
	inline bool Touches(const FEye& Eye, const FSpot& A, const FSpot& B, const FSpot& C)
	{
		FSpot Held[2][12] = { { A, B, C } };
		int Count = 3, Which = 0;
		for (const FEdge& Each : Eye.Edges)
		{
			const FSpot* const From = Held[Which];
			FSpot* const To = Held[1 - Which];
			int Left = 0;
			for (int At = 0; At < Count; ++At)
			{
				const FSpot& Here = From[At];
				const FSpot& Next = From[(At + 1) % Count];
				const double Out = Dot(Each.Way, Here) - Each.Off, NextOut = Dot(Each.Way, Next) - Each.Off;
				if (Out <= 0.0)
				{
					To[Left++] = Here;
				}
				if ((Out <= 0.0) != (NextOut <= 0.0))
				{
					const double Share = Out / (Out - NextOut);
					To[Left++] = { Here.X + (Next.X - Here.X) * Share, Here.Y + (Next.Y - Here.Y) * Share, Here.Z + (Next.Z - Here.Z) * Share };
				}
			}
			if (Left == 0)
			{
				return false;
			}
			Count = Left;
			Which = 1 - Which;
		}
		return true;
	}

	/** As Unreal's own question about a box: no, only where all of it lies outside of one edge. */
	inline bool BoxMayTouch(const FEye& Eye, const FSpot& Middle, const FSpot& Half)
	{
		for (const FEdge& Each : Eye.Edges)
		{
			if (Dot(Each.Way, Middle) - Each.Off > std::fabs(Each.Way.X) * Half.X + std::fabs(Each.Way.Y) * Half.Y + std::fabs(Each.Way.Z) * Half.Z)
			{
				return false;
			}
		}
		return true;
	}
}
