#include "Battle/LandWoodsLine.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>

namespace LandWoodsLine
{
	namespace
	{
		using Point = std::pair<double, double>;
		/** A corner of the rules' squares, by its column and row. */
		using Knot = std::pair<int, int>;

		/** A square's side is cut in so many pieces before the line is laid. */
		constexpr int Pieces = 6;
		/**
		 * How soft the woods' edge is, in squares' sides: at this distance outside a square (15 m) nothing is left of it. The
		 * line runs where so much wood is left. Half would be the edge itself, and an inner corner is then cut 5 m outside;
		 * at this level a straight edge's line lies 2 m inside and an inner corner's 2.5 m outside. A lone square's middle
		 * has 0.9 of its wood left and a lone clearing's 0.1, so every middle lies on its right side; where two woods touch
		 * at a corner it is a half, so they stay two.
		 */
		constexpr double SoftCells = 0.6, Level = 0.62;
		/** Then it is drawn taut, as a cord is, so that a stair becomes a slant: so often at most (a lone square's line hardly, it must stay a wood's size). */
		constexpr int Pulls = 24;
		/** One straight stretch stands for the line while it runs no farther off than this, metres, and turns away no more than this (a cosine: 22 degrees). */
		constexpr double Needless = 0.7, Turned = 0.927;

		/** The squares that are woods. */
		struct Plan
		{
			int Cols = 0, Rows = 0;
			double Cell = 25.0;
			std::vector<uint8_t> Is;

			bool At(int Col, int Row) const
			{
				return Col >= 0 && Row >= 0 && Col < Cols && Row < Rows && Is[static_cast<size_t>(Row) * static_cast<size_t>(Cols) + static_cast<size_t>(Col)] != 0;
			}

			/** How much of the woods is left at a point when their edges are blurred, 0 to 1, and which way it grows. */
			double Wood(const Point& P, double& Gx, double& Gy) const
			{
				// (the share of a soft spot that lies before a line so far off, and how fast it grows)
				const double Soft = SoftCells * Cell;
				auto Before = [Soft](double Off) { const double T = std::clamp(Off / Soft, -1.0, 1.0); return 0.5 + 0.75 * T - 0.25 * T * T * T; };
				auto Grows = [Soft](double Off) { const double T = std::clamp(Off / Soft, -1.0, 1.0); return 0.75 * (1.0 - T * T) / Soft; };
				const int Col = static_cast<int>(std::floor(P.first / Cell)), Row = static_cast<int>(std::floor(P.second / Cell));
				double Wx[3], Wy[3], Dx[3], Dy[3];
				for (int K = 0; K < 3; ++K)
				{
					const double X0 = P.first - (Col + K - 1) * Cell, Y0 = P.second - (Row + K - 1) * Cell;
					Wx[K] = Before(X0) - Before(X0 - Cell);
					Wy[K] = Before(Y0) - Before(Y0 - Cell);
					Dx[K] = Grows(X0) - Grows(X0 - Cell);
					Dy[K] = Grows(Y0) - Grows(Y0 - Cell);
				}
				double Is0 = 0.0;
				Gx = Gy = 0.0;
				for (int R = 0; R < 3; ++R)
				{
					for (int C = 0; C < 3; ++C)
					{
						if (!At(Col + C - 1, Row + R - 1)) continue;
						Is0 += Wx[C] * Wy[R];
						Gx += Dx[C] * Wy[R];
						Gy += Wx[C] * Dy[R];
					}
				}
				return Is0;
			}
		};

		/** A point of the squares' edge, moved in to where the line runs. */
		Point Laid(const Plan& Woods, Point P)
		{
			for (int Step = 0; Step < 12; ++Step)
			{
				double Gx = 0.0, Gy = 0.0;
				const double Off = Level - Woods.Wood(P, Gx, Gy), Steep = std::hypot(Gx, Gy);
				if (std::abs(Off) < 0.002 || Steep < 1e-6) break;
				const double Go = std::clamp(Off / Steep, -3.0, 3.0);
				P.first += Go * Gx / Steep;
				P.second += Go * Gy / Steep;
			}
			return P;
		}

		/** A line's points, drawn taut from the inside. bShut: it closes on itself, its last point next to its first. */
		void Pull(const Plan& Woods, std::vector<Point>& Line, bool bShut, int Times)
		{
			const size_t N = Line.size();
			if (N < 3) return;
			std::vector<Point> Was;
			for (int Time = 0; Time < Times; ++Time)
			{
				Was = Line;
				for (size_t K = 0; K < N; ++K)
				{
					if (!bShut && (K == 0 || K + 1 == N)) continue;
					const Point& A = Was[(K + N - 1) % N];
					const Point& B = Was[(K + 1) % N];
					const Point To{ 0.5 * Was[K].first + 0.25 * (A.first + B.first), 0.5 * Was[K].second + 0.25 * (A.second + B.second) };
					double Gx = 0.0, Gy = 0.0;
					if (Woods.Wood(To, Gx, Gy) >= Level - 0.004) Line[K] = To;
				}
			}
		}

		/** Whether one straight stretch from A to B can stand for the line between them: no point far off it, no piece far turned. */
		bool Straight(const std::vector<Point>& Line, size_t A, size_t B)
		{
			const size_t N = Line.size();
			const Point& From = Line[A % N];
			const double Dx = Line[B % N].first - From.first, Dy = Line[B % N].second - From.second, Long = std::hypot(Dx, Dy);
			if (Long <= 0.0) return false;
			for (size_t K = A; K < B; ++K)
			{
				const Point& Here = Line[K % N];
				const Point& Next = Line[(K + 1) % N];
				const double Off = std::abs((Next.first - From.first) * Dy - (Next.second - From.second) * Dx) / Long;
				const double Px = Next.first - Here.first, Py = Next.second - Here.second;
				if (Off > Needless || Px * Dx + Py * Dy < Turned * std::hypot(Px, Py) * Long) return false;
			}
			return true;
		}

		/** The points of a line that its shape needs, by place: from First on, each as far along as one straight stretch goes. Last: the place it ends at. */
		std::vector<size_t> Needed(const std::vector<Point>& Line, size_t First, size_t Last)
		{
			std::vector<size_t> Kept{ First };
			while (Kept.back() < Last)
			{
				size_t To = Kept.back() + 1;
				while (To < Last && Straight(Line, Kept.back(), To + 1)) ++To;
				Kept.push_back(To);
			}
			return Kept;
		}
	}

	std::vector<Point> Round(const LandFeed::Field& F, const double* Box)
	{
		std::vector<Point> Drawn;
		if (F.Cols <= 0 || F.Rows <= 0 || F.Cell <= 0.0 || F.Ground.size() < static_cast<size_t>(F.Cols) * static_cast<size_t>(F.Rows))
		{
			return Drawn;
		}
		Plan Woods;
		Woods.Cols = F.Cols;
		Woods.Rows = F.Rows;
		Woods.Cell = F.Cell;
		Woods.Is.resize(static_cast<size_t>(F.Cols) * static_cast<size_t>(F.Rows));
		for (size_t K = 0; K < Woods.Is.size(); ++K)
		{
			const size_t Kind = F.Ground[K];
			Woods.Is[K] = Kind < F.Grounds.size() && F.Grounds[Kind] == "woods" ? 1 : 0;
		}
		const int C0 = std::max(0, static_cast<int>(std::floor(Box[0] / F.Cell))), C1 = std::min(F.Cols - 1, static_cast<int>(std::floor(Box[2] / F.Cell)));
		const int R0 = std::max(0, static_cast<int>(std::floor(Box[1] / F.Cell))), R1 = std::min(F.Rows - 1, static_cast<int>(std::floor(Box[3] / F.Cell)));
		// Each side of a wood's square with no wood beyond it, walked with the wood on the left. From a corner go one or two
		// (two woods that touch at a corner).
		std::map<Knot, std::vector<Knot>> Sides;
		std::map<Knot, int> Comes;
		auto Side = [&](int Ax, int Ay, int Bx, int By)
		{
			Sides[{ Ax, Ay }].push_back({ Bx, By });
			++Comes[{ Bx, By }];
		};
		for (int Row = R0; Row <= R1; ++Row)
		{
			for (int Col = C0; Col <= C1; ++Col)
			{
				if (!Woods.At(Col, Row)) continue;
				if (!Woods.At(Col, Row - 1)) Side(Col, Row, Col + 1, Row);
				if (!Woods.At(Col + 1, Row)) Side(Col + 1, Row, Col + 1, Row + 1);
				if (!Woods.At(Col, Row + 1)) Side(Col + 1, Row + 1, Col, Row + 1);
				if (!Woods.At(Col - 1, Row)) Side(Col, Row + 1, Col, Row);
			}
		}
		// Joined into lines: first those that begin at the box's edge (their wood goes on beyond it), then the closed ones.
		auto Walk = [&](const Knot& From)
		{
			std::vector<Knot> Way{ From };
			for (;;)
			{
				const Knot At = Way.back();
				std::vector<Knot>& Next = Sides[At];
				if (Next.empty()) break;
				size_t Take = 0;
				if (Next.size() > 1 && Way.size() > 1)
				{
					// (round its own square, not over into the wood that touches it there: the turn to the left)
					const Knot& Was = Way[Way.size() - 2];
					auto Turn = [&](const Knot& To) { return (At.first - Was.first) * (To.second - At.second) - (At.second - Was.second) * (To.first - At.first); };
					Take = Turn(Next[1]) > Turn(Next[0]) ? 1 : 0;
				}
				const Knot To = Next[Take];
				Next.erase(Next.begin() + static_cast<std::ptrdiff_t>(Take));
				Way.push_back(To);
				if (To == From)
				{
					// (shut, unless this corner is where the same line passes a second time: then its other way on is the
					// one round the square it comes along)
					const std::vector<Knot>& Other = Sides[From];
					auto Turn = [&](const Knot& On) { return (To.first - At.first) * (On.second - To.second) - (To.second - At.second) * (On.first - To.first); };
					if (Other.empty() || Turn(Way[1]) > Turn(Other.front())) break;
				}
			}
			if (Way.size() < 2) return;
			const bool bShut = Way.front() == Way.back();
			std::vector<Point> Line;
			for (size_t K = 0; K + 1 < Way.size(); ++K)
			{
				for (int Piece = 0; Piece < Pieces; ++Piece)
				{
					// (never a corner itself: where two woods touch at one, no way leads in)
					const double T = (Piece + 0.5) / Pieces;
					Line.push_back(Laid(Woods, { (Way[K].first + (Way[K + 1].first - Way[K].first) * T) * F.Cell, (Way[K].second + (Way[K + 1].second - Way[K].second) * T) * F.Cell }));
				}
			}
			Pull(Woods, Line, bShut, std::min(static_cast<int>(Way.size()) - 1, Pulls));
			// (a closed line is gone round twice, the second time from the first bend found)
			std::vector<size_t> Kept = Needed(Line, 0, bShut ? Line.size() : Line.size() - 1);
			if (bShut) Kept = Needed(Line, Kept[1], Kept[1] + Line.size());
			for (size_t K = 0; K + 1 < Kept.size(); ++K)
			{
				Drawn.push_back(Line[Kept[K] % Line.size()]);
				Drawn.push_back(Line[Kept[K + 1] % Line.size()]);
			}
		};
		std::vector<Knot> Starts;
		for (const auto& [At, Next] : Sides)
		{
			const auto In = Comes.find(At);
			if (static_cast<int>(Next.size()) > (In == Comes.end() ? 0 : In->second)) Starts.push_back(At);
		}
		for (const Knot& At : Starts) Walk(At);
		std::vector<Knot> Rest;
		for (const auto& [At, Next] : Sides)
		{
			if (!Next.empty()) Rest.push_back(At);
		}
		for (const Knot& At : Rest)
		{
			while (!Sides[At].empty()) Walk(At);
		}
		return Drawn;
	}
}
