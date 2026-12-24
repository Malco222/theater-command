#pragma once

// What every page of the admiral's screen must keep to, whatever stands on it: nothing off the picture that is to be read
// or clicked, no words on other words, nothing Slate would lay in another order than the list.

#include "Battle/SeaAdmiral.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace SheetCheck
{
	using SeaAdmiral::Item;
	using SeaAdmiral::Shape;
	using SeaAdmiral::Sheet;

	struct Room
	{
		double L = 0.0, T = 0.0, R = 0.0, B = 0.0;
		bool Meets(const Room& O, double By) const { return std::min(R, O.R) - std::max(L, O.L) > By && std::min(B, O.B) - std::max(T, O.T) > By; }
		double Shares(const Room& O) const { return std::max(0.0, std::min(R, O.R) - std::max(L, O.L)) * std::max(0.0, std::min(B, O.B) - std::max(T, O.T)); }
		double Area() const { return std::max(0.0, R - L) * std::max(0.0, B - T); }
		bool Holds(const Room& O) const { return L <= O.L + 0.5 && T <= O.T + 0.5 && R >= O.R - 0.5 && B >= O.B - 0.5; }
	};

	/** What an item covers; a line of words only its letters, not its line's empty head and foot. */
	inline Room RoomOf(const Sheet& P, const Item& I)
	{
		if (I.What == Shape::Line || I.What == Shape::Triangle)
		{
			Room A{ 1e9, 1e9, -1e9, -1e9 };
			for (int K = 0; K < I.Count; ++K)
			{
				const auto& Q = P.Points[static_cast<size_t>(I.First + K)];
				A.L = std::min(A.L, static_cast<double>(Q.X));
				A.R = std::max(A.R, static_cast<double>(Q.X));
				A.T = std::min(A.T, static_cast<double>(Q.Y));
				A.B = std::max(A.B, static_cast<double>(Q.Y));
			}
			const double H = I.Thick * 0.5;
			return { A.L - H, A.T - H, A.R + H, A.B + H };
		}
		if (I.What == Shape::Words)
		{
			const double Em = I.Size * 4.0 / 3.0;
			return { I.X, I.Y + Em * 0.2, I.X + I.W, I.Y + Em * 1.0 };
		}
		return { I.X, I.Y, I.X + I.W, I.Y + I.H };
	}

	/** The names over the ships (SeaAdmiralPaint.cpp's OnTag). A name slides past its neighbours to a new place, so they are
	 * held to all this only at rest. */
	inline bool Name(const Item& I) { return I.Layer >= 4 && I.Layer < 10; }

	/** The first fault of a page, or nothing. bRest: the ships' names have come to their places. */
	inline std::string Fault(const Sheet& P, bool bRest)
	{
		char Said[600];
		const auto Called = [&P](const Item& I) { return I.What == Shape::Words ? "\"" + P.WordOf(I) + "\"" : "shape " + std::to_string(static_cast<int>(I.What)); };
		int Layer = 0;
		std::vector<Room> At(P.Items.size());
		for (size_t K = 0; K < P.Items.size(); ++K)
		{
			const Item& I = P.Items[K];
			if (I.Layer < Layer || I.Layer > 40) return "layers out of order";
			Layer = I.Layer;
			if ((I.What == Shape::Line || I.What == Shape::Triangle) && (I.First < 0 || I.Count < 2 || static_cast<size_t>(I.First + I.Count) > P.Points.size())) return "points out of the list";
			const Room R = At[K] = RoomOf(P, I);
			if (!std::isfinite(R.L + R.T + R.R + R.B) || !std::isfinite(I.Radius + I.Thick + I.Fill.A + I.Edge.A)) return "not a number in " + Called(I);
			if (std::abs(R.L) > 60000.0 || std::abs(R.R) > 60000.0 || std::abs(R.T) > 60000.0 || std::abs(R.B) > 60000.0) return "far off the picture: " + Called(I);
			if (I.What == Shape::Words)
			{
				if (I.Word < 0 || P.WordOf(I).empty()) return "empty words";
				if (I.Size < 6) return "words too small: " + Called(I);
				// (a name may be cut with dots; what a ship is doing, in capitals, is said in a shorter word instead)
				const std::string& S = P.WordOf(I);
				if (S.size() > 5 && S.compare(S.size() - 3, 3, "\xE2\x80\xA6") == 0 && S[0] >= 'A' && S[0] <= 'Z' && S[1] >= 'A' && S[1] <= 'Z') return "cut short: " + Called(I);
				if (I.Fill.A > 0.05f && (R.L < -0.5 || R.T < -0.5 || R.R > P.Wide + 0.5 || R.B > P.High + 0.5))
				{
					std::snprintf(Said, sizeof Said, "words off the picture: %s at %.0f %.0f to %.0f %.0f of %.0f x %.0f", Called(I).c_str(), R.L, R.T, R.R, R.B, P.Wide, P.High);
					return Said;
				}
			}
		}
		for (const auto& S : P.Spots)
			if (S.X < -0.5 || S.Y < -0.5 || S.X + S.W > P.Wide + 0.5 || S.Y + S.H > P.High + 0.5 || S.W < 8.0 || S.H < 8.0) return "a button off the picture or too small: " + P.Book->Text(S.Name);
		// Words on words: only where a plate between the two hides the lower.
		std::vector<size_t> Lines;
		for (size_t K = 0; K < P.Items.size(); ++K)
			if (P.Items[K].What == Shape::Words && P.Items[K].Fill.A > 0.12f) Lines.push_back(K);
		for (size_t A = 0; A < Lines.size(); ++A)
			for (size_t B = A + 1; B < Lines.size(); ++B)
			{
				const size_t I = Lines[A], J = Lines[B];
				// (bare words have their own shadow under them)
				if (!At[I].Meets(At[J], 1.5) || P.Items[I].Word == P.Items[J].Word || (!bRest && Name(P.Items[I]))) continue;
				bool bHid = false;
				for (size_t K = I + 1; K < J && !bHid; ++K)
					bHid = (P.Items[K].What == Shape::Box || P.Items[K].What == Shape::Round) && P.Items[K].Fill.A >= 0.5f * P.Items[J].Fill.A && At[K].Holds(At[J]);
				if (!bHid) return "words on words: " + Called(P.Items[I]) + " under " + Called(P.Items[J]);
			}
		return std::string();
	}

	/** Slate's own order: in one layer it lays all of a kind together, where the first of that kind stood, so a thing over
	 * another of its own layer must be of a kind that came no earlier. bFine: rounded boxes of another size, words of another
	 * size and lines of another thickness are kinds of their own, as where the engine cannot lay them together. */
	inline std::string SlateFault(const Sheet& P, bool bFine, bool bRest)
	{
		using Kind = std::tuple<int, int, int, int, int>;
		std::vector<Room> At(P.Items.size());
		for (size_t K = 0; K < P.Items.size(); ++K) At[K] = RoomOf(P, P.Items[K]);
		const auto KindOf = [bFine](const Item& I) -> Kind
		{
			const int W = I.What == Shape::Triangle ? static_cast<int>(Shape::Line) : static_cast<int>(I.What);
			if (I.What == Shape::Flag) return { W, I.Picture, 0, 0, 0 };
			if (!bFine) return { W, 0, 0, 0, 0 };
			if (I.What == Shape::Round) return { W, static_cast<int>(std::lround(I.W * 8)), static_cast<int>(std::lround(I.H * 8)), static_cast<int>(std::lround(I.Radius * 8)), static_cast<int>(std::lround(I.Thick * 8)) };
			if (I.What == Shape::Words) return { W, I.Size, I.bBold, 0, 0 };
			if (I.What == Shape::Line || I.What == Shape::Triangle) return { W, I.What == Shape::Line ? static_cast<int>(std::lround(I.Thick * 8)) : -1, 0, 0, 0 };
			return { W, 0, 0, 0, 0 };
		};
		for (size_t From = 0; From < P.Items.size();)
		{
			size_t To = From;
			std::map<Kind, int> First;
			std::vector<int> Rank;
			for (; To < P.Items.size() && P.Items[To].Layer == P.Items[From].Layer; ++To) Rank.push_back(First.emplace(KindOf(P.Items[To]), static_cast<int>(First.size())).first->second);
			// (the one laid last by Slate, I, hides a good part of J, which should lie over it. A line hides little, a frame nothing.)
			for (size_t I = From; I < To; ++I)
			{
				const Item& A = P.Items[I];
				if (A.Fill.A < 0.3f || A.What == Shape::Line || (!bRest && Name(A))) continue;
				for (size_t J = I + 1; J < To; ++J)
				{
					const Item& B = P.Items[J];
					if (Rank[I - From] <= Rank[J - From] || B.Fill.A + B.Edge.A < 0.05f || At[I].Shares(At[J]) < (B.What == Shape::Words ? 0.05 : 0.25) * At[J].Area()) continue;
					char Said[400];
					std::snprintf(Said, sizeof Said, "Slate would lay kind %d \"%s\" over kind %d \"%s\" in layer %d (%.0f %.0f)", static_cast<int>(A.What), P.WordOf(A).c_str(), static_cast<int>(B.What), P.WordOf(B).c_str(),
						static_cast<int>(A.Layer), At[J].L, At[J].T);
					return Said;
				}
			}
			From = To;
		}
		return std::string();
	}
}
