#pragma once

#include "Battle/LandTags.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

/**
 * The plain way to lay the names (Battle/LandTags as it stood until 25 December 2026): every place beside and under
 * everything in the way is weighed for every name, the same place many times over. Kept here, word for word, as the
 * yardstick: the game's quicker way must give these places to the last digit (land_tags_test.cpp, "the same places").
 */
namespace PlainTags
{
	using LandTags::Box;
	using LandTags::Gap;
	using LandTags::Place;
	using LandTags::Want;

	namespace
	{
		/** Down is dearer than up or aside: under its place a name lies on its own unit. */
		constexpr double Down = 1.4;
		/** How much nearer another side must be before a name leaves the one it is on: this share of the way between. */
		constexpr double Stay = 0.5;
		/** A move longer than this in one frame is a change of side, and slides; a shorter one follows its neighbour. */
		constexpr double Step = 22.0;
		/** The slide's rate: most of the way in a sixth of a second. */
		constexpr double Slide = 12.0;

		double Held(double V, double Lo, double Hi)
		{
			return std::max(Lo, std::min(V, std::max(Lo, Hi)));
		}
	}

	class Layout
	{
	public:
		const std::vector<Place>& Lay(const std::vector<Want>& Wants, const std::vector<Box>& Taken, const Box& Field, double Dt)
		{
			++Round;
			Places.assign(Wants.size(), Place());
			Full = Taken;
			Order.clear();
			for (size_t K = 0; K < Wants.size(); ++K)
			{
				const Want& One = Wants[K];
				Place& P = Places[K];
				P.X = Held(One.X, Field.L, Field.R - One.W);
				P.Y = Held(One.Y, Field.T, Field.B - One.H);
				P.bEdge = std::fabs(P.X - One.X) > 0.5 || std::fabs(P.Y - One.Y) > 0.5;
				Order.push_back(K);
			}
			std::sort(Order.begin(), Order.end(), [&](size_t A, size_t B) {
				if (Places[A].bEdge != Places[B].bEdge) return !Places[A].bEdge;
				if (Wants[A].bMine != Wants[B].bMine) return Wants[A].bMine;
				return Wants[A].Block < Wants[B].Block;
			});
			for (const size_t K : Order)
			{
				const Want& One = Wants[K];
				Place& P = Places[K];
				const double HomeX = P.X, HomeY = P.Y, LastX = Field.R - One.W, LastY = Field.B - One.H;
				const auto Known = Stands.find(One.Block);
				const bool bKnown = Known != Stands.end() && Known->second.Seen + 1 == Round;
				const double WasX = bKnown ? Known->second.X : 0.0, WasY = bKnown ? Known->second.Y : 0.0;
				double BestX = HomeX, BestY = HomeY, Best = std::numeric_limits<double>::infinity();
				auto Try = [&](double X, double Y) {
					if (X < Field.L - 0.01 || Y < Field.T - 0.01 || X > LastX + 0.01 || Y > LastY + 0.01) return;
					const double Ax = X - HomeX, Ay = Y - HomeY;
					double Cost = std::hypot(Ax, Ay > 0.0 ? Ay * Down : Ay);
					if (bKnown) Cost += Stay * std::hypot(Ax - WasX, Ay - WasY);
					if (Cost >= Best) return;
					for (const Box& F : Full)
					{
						if (X < F.R + Gap - 0.01 && X + One.W + Gap - 0.01 > F.L && Y < F.B + Gap - 0.01 && Y + One.H + Gap - 0.01 > F.T) return;
					}
					Best = Cost;
					BestX = X;
					BestY = Y;
				};
				Try(HomeX, HomeY);
				// (else against the edge of something in the way: first of what stands near, then of anything)
				for (int Far = 0; Far < 2 && Best == std::numeric_limits<double>::infinity(); ++Far)
				{
					Xs.assign(1, HomeX);
					Ys.assign(1, HomeY);
					for (const Box& F : Full)
					{
						if (Far == 0 && (F.L > HomeX + 2.0 * One.W || F.R < HomeX - One.W || F.T > HomeY + 6.0 * One.H || F.B < HomeY - 5.0 * One.H)) continue;
						Xs.push_back(F.L - One.W - Gap);
						Xs.push_back(F.R + Gap);
						Ys.push_back(F.T - One.H - Gap);
						Ys.push_back(F.B + Gap);
					}
					for (const double Y : Ys)
					{
						for (const double X : Xs) Try(X, Y);
					}
				}
				// (no room left anywhere: over its unit, as it would stand by itself)
				Stand& S = Stands[One.Block];
				const double Ox = BestX - HomeX, Oy = BestY - HomeY;
				if (!bKnown)
				{
					S = Stand();
				}
				else if (std::hypot(Ox - S.X, Oy - S.Y) > Step)
				{
					S.LagX += S.X - Ox;
					S.LagY += S.Y - Oy;
				}
				const double Left = std::exp(-Slide * std::max(0.0, Dt));
				S.LagX *= Left;
				S.LagY *= Left;
				S.X = Ox;
				S.Y = Oy;
				S.Seen = Round;
				Full.push_back({ BestX, BestY, BestX + One.W, BestY + One.H });
				P.X = Held(BestX + S.LagX, Field.L, LastX);
				P.Y = Held(BestY + S.LagY, Field.T, LastY);
				P.bAside = std::fabs(P.X - HomeX) > 0.5 || std::fabs(P.Y - HomeY) > 0.5;
			}
			// (none slides across another: one that would lie over a name on its way stands in its new place at once. Two printed
			// over each other are neither, however short it is: the MacBook Air's pictures of 25 December)
			for (bool bAgain = true; bAgain;)
			{
				bAgain = false;
				for (size_t A = 0; A < Wants.size(); ++A)
				{
					Stand& S = Stands[Wants[A].Block];
					if (std::hypot(S.LagX, S.LagY) < 0.5) continue;
					const Place& P = Places[A];
					bool bOver = false;
					for (size_t B = 0; B < Wants.size() && !bOver; ++B)
					{
						const Place& Q = Places[B];
						bOver = B != A && P.X < Q.X + Wants[B].W && P.X + Wants[A].W > Q.X && P.Y < Q.Y + Wants[B].H && P.Y + Wants[A].H > Q.Y;
					}
					if (!bOver) continue;
					S.LagX = S.LagY = 0.0;
					const double HomeX = Held(Wants[A].X, Field.L, Field.R - Wants[A].W), HomeY = Held(Wants[A].Y, Field.T, Field.B - Wants[A].H);
					Places[A].X = HomeX + S.X;
					Places[A].Y = HomeY + S.Y;
					Places[A].bAside = std::fabs(S.X) > 0.5 || std::fabs(S.Y) > 0.5;
					bAgain = true;
				}
			}
			if (Stands.size() > Wants.size())
			{
				for (auto It = Stands.begin(); It != Stands.end();)
				{
					It = It->second.Seen == Round ? std::next(It) : Stands.erase(It);
				}
			}
			return Places;
		}

	private:
		struct Stand
		{
			double X = 0.0, Y = 0.0, LagX = 0.0, LagY = 0.0;
			unsigned Seen = 0;
		};
		std::unordered_map<int, Stand> Stands;
		unsigned Round = 0;
		std::vector<Place> Places;
		std::vector<Box> Full;
		std::vector<size_t> Order;
		std::vector<double> Xs, Ys;
	};
}
