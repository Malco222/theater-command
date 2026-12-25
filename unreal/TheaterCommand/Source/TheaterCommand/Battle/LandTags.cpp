#include "Battle/LandTags.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace LandTags
{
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

		/** The height of a level strip of the screen: a little more than a name's. */
		constexpr double StripHigh = 32.0;
		/** Far more than any rounding, far less than a place can differ by. */
		constexpr double Hair = 1e-9;
		/** Slack for the rounding of a distance, where one is weighed against a bound on another. */
		constexpr double Slack = 1e-6;
	}

	void Layout::Reset()
	{
		Stands.clear();
		Places.clear();
	}

	const std::vector<Place>& Layout::Lay(const std::vector<Want>& Wants, const std::vector<Box>& Taken, const Box& Field, double Dt)
	{
		++Round;
		Places.assign(Wants.size(), Place());
		Full = Taken;
		// (the screen in level strips, each with what lies in it or within a gap of it: a place is asked only against those)
		const double StripsTop = Field.T - 2.0 * StripHigh;
		const size_t StripCount = static_cast<size_t>(std::max(1.0, std::ceil((Field.B - StripsTop) / StripHigh) + 2.0));
		if (Strips.size() < StripCount) Strips.resize(StripCount);
		for (std::vector<size_t>& Strip : Strips) Strip.clear();
		auto StripOf = [&](double Y) { return static_cast<size_t>(std::max(0.0, std::min(std::floor((Y - StripsTop) / StripHigh), static_cast<double>(StripCount - 1)))); };
		auto Shelve = [&](size_t N) {
			for (size_t Strip = StripOf(Full[N].T - Gap - 1.0); Strip <= StripOf(Full[N].B + Gap + 1.0); ++Strip) Strips[Strip].push_back(N);
		};
		for (size_t N = 0; N < Full.size(); ++N) Shelve(N);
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
			size_t BestNth = 0;
			// (is a place clear of all that is laid and taken: what was last in the way is asked first, for the next place
			// weighed mostly lies beside the last)
			size_t InWay = 0;
			auto Clear = [&](double X, double Y) {
				auto Over = [&](const Box& F) { return X < F.R + Gap - 0.01 && X + One.W + Gap - 0.01 > F.L && Y < F.B + Gap - 0.01 && Y + One.H + Gap - 0.01 > F.T; };
				if (InWay < Full.size() && Over(Full[InWay])) return false;
				// (only what lies in the strips of the screen this place lies in can be in its way)
				for (size_t Strip = StripOf(Y - 1.0); Strip <= StripOf(Y + One.H + 1.0); ++Strip)
				{
					for (const size_t N : Strips[Strip])
					{
						if (Over(Full[N]))
						{
							InWay = N;
							return false;
						}
					}
				}
				return true;
			};
			if (HomeX >= Field.L - 0.01 && HomeY >= Field.T - 0.01 && HomeX <= LastX + 0.01 && HomeY <= LastY + 0.01 && Clear(HomeX, HomeY))
			{
				Best = 0.0;
			}
			// (else against the edge of something in the way: first of what stands near, then of anything. The place that
			// costs least, and of two that cost the same the one first in this order: each row of places, as its edge came,
			// and in the row each place as its edge came.
			// In a battle of a hundred names, most of them pinned at the edges of the view, that was fifty thousand places
			// to weigh for one name, every frame: the same few over and over, half of them off the field. Here each is
			// weighed once, the nearest rows and in them the nearest places first, and no more of them once none left can
			// cost less than the best found: the same place to the last digit, for a small part of the work)
			for (int Far = 0; Far < 2 && Best == std::numeric_limits<double>::infinity(); ++Far)
			{
				Cols.clear();
				Rows.clear();
				// (a place off the field is not weighed, but keeps its number in the order)
				size_t Skipped = 0, SkippedRows = 0;
				auto Col = [&](double X) {
					if (X >= Field.L - 0.01 && X <= LastX + 0.01) Cols.push_back({ std::fabs(X - HomeX), X, Cols.size() + Skipped });
					else ++Skipped;
				};
				auto Row = [&](double Y) {
					const double Ay = Y - HomeY;
					if (Y >= Field.T - 0.01 && Y <= LastY + 0.01) Rows.push_back({ std::fabs(Ay > 0.0 ? Ay * Down : Ay) + (bKnown ? Stay * std::fabs(Ay - WasY) : 0.0), Y, Rows.size() + SkippedRows });
					else ++SkippedRows;
				};
				Col(HomeX);
				Row(HomeY);
				for (const Box& F : Full)
				{
					if (Far == 0 && (F.L > HomeX + 2.0 * One.W || F.R < HomeX - One.W || F.T > HomeY + 6.0 * One.H || F.B < HomeY - 5.0 * One.H)) continue;
					Col(F.L - One.W - Gap);
					Col(F.R + Gap);
					Row(F.T - One.H - Gap);
					Row(F.B + Gap);
				}
				const size_t Wide = Cols.size() + Skipped;
				std::sort(Cols.begin(), Cols.end());
				std::sort(Rows.begin(), Rows.end());
				for (size_t R = 0; R < Rows.size(); ++R)
				{
					const Edge& Across = Rows[R];
					if (Across.Least > Best + Slack) break;
					// (the same row offered again by another edge: weighed already)
					if (R > 0 && Across.At == Rows[R - 1].At) continue;
					const double Y = Across.At, Ay = Y - HomeY, Deep = Ay > 0.0 ? Ay * Down : Ay;
					// (what lies level with this row shuts a stretch of it each; where those leave no opening, as on a
					// screen with no room left, the row is done without weighing a place in it. A stretch is taken a hair
					// short, so that whatever it shuts is shut for certain, and Clear has the last word on the rest)
					Shut.clear();
					for (size_t Strip = StripOf(Y - 1.0); Strip <= StripOf(Y + One.H + 1.0); ++Strip)
					{
						for (const size_t N : Strips[Strip])
						{
							const Box& F = Full[N];
							if (Y < F.B + Gap - 0.01 && Y + One.H + Gap - 0.01 > F.T) Shut.emplace_back(F.L - One.W - Gap + 0.01 + Hair, F.R + Gap - 0.01 - Hair);
						}
					}
					std::sort(Shut.begin(), Shut.end());
					Open.clear();
					double Reach = Field.L - 1.0;
					for (const std::pair<double, double>& Stretch : Shut)
					{
						if (Stretch.first >= Reach && Stretch.first >= Field.L - 0.01) Open.emplace_back(Reach, Stretch.first);
						Reach = std::max(Reach, Stretch.second);
					}
					if (Reach <= LastX + 0.01) Open.emplace_back(Reach, LastX + 1.0);
					if (Open.empty()) continue;
					for (size_t C = 0; C < Cols.size(); ++C)
					{
						const Edge& Along = Cols[C];
						if (C > 0 && Along.At == Cols[C - 1].At) continue;
						// (further aside than the best place costs: so are all that follow)
						if (Along.Least > Best + Slack) break;
						const double X = Along.At, Ax = X - HomeX;
						bool bOpen = false;
						for (const std::pair<double, double>& Way : Open) bOpen = bOpen || (X >= Way.first && X <= Way.second);
						if (!bOpen) continue;
						double Cost = std::hypot(Ax, Deep);
						if (Cost > Best + Slack) break;
						if (bKnown) Cost += Stay * std::hypot(Ax - WasX, Ay - WasY);
						const size_t Nth = Across.Nth * Wide + Along.Nth;
						if (Cost > Best || (Cost == Best && Nth > BestNth) || !Clear(X, Y)) continue;
						Best = Cost;
						BestX = X;
						BestY = Y;
						BestNth = Nth;
					}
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
			Shelve(Full.size() - 1);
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
}
