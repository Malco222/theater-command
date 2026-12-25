#include "Battle/CardShip.h"

#include "Battle/NavyKin.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace CardShipParts
{
	/** Metres: from the middle of one machine to the next, over and along the deck, and from each to the ends of her nose, her tail
	 * and her wings (the Hellcat's, the largest of them: 13.1 across and 10.2 long). */
	constexpr double Abreast = 13.6, Rows = 13.0, Nose = 4.4, Tail = 6.0, Wing = 6.6;
	constexpr int RowsMost = 5;
	/** How far the first row stands aft of the ship's middle, as a share of her length: clear of the island. */
	constexpr double FirstRow = 0.1;
	/** A deck is level under a machine to this, metres: an arrester wire, a lift's edge. */
	constexpr double Level = 0.4;
	/** Where the deck is felt for under each machine: her middle, nose, tail, wing tips and the middles of her wings. */
	constexpr std::array<std::array<double, 2>, 7> Feet = { { { 0.0, 0.0 }, { -Nose, 0.0 }, { Tail, 0.0 }, { 0.0, -Wing }, { 0.0, Wing }, { 0.0, -0.5 * Wing }, { 0.0, 0.5 * Wing } } };
	constexpr double Nothing = -1.0e9;
}

bool CardShip::OnCards(const std::string& Kind)
{
	return Kind == "Battleship" || Kind == "Carrier" || Kind == "Cruiser" || Kind == "Destroyer" || Kind == "Submarine";
}

std::vector<std::string> CardShip::FilesOf(const std::string& Kind, const std::string& Nation)
{
	return { Kind + "_" + NavyKin::ShipsOf(Nation), Kind };
}

std::string CardShip::DeckPlane(const std::string& Nation, int Year)
{
	if (NavyKin::ShipsOf(Nation) == "JAP")
	{
		return "Zero";
	}
	return Nation == "USA" && Year >= 1943 ? "Hellcat" : "CarrierFighter";
}

std::vector<CardShip::Spot> CardShip::Park(const std::vector<float>& At, const std::vector<uint32_t>& Corners, double Metre)
{
	using namespace CardShipParts;
	const size_t Points = At.size() / 3;
	if (Points == 0 || Metre <= 0.0)
	{
		return {};
	}
	double Ahead = At[0], Astern = At[0];
	for (size_t K = 0; K < Points; ++K)
	{
		Ahead = std::min(Ahead, static_cast<double>(At[K * 3]));
		Astern = std::max(Astern, static_cast<double>(At[K * 3]));
	}
	const double Middle = 0.5 * (Ahead + Astern) / Metre, Length = (Astern - Ahead) / Metre;
	std::vector<Spot> Asked;
	for (int Row = 0; Row < RowsMost; ++Row)
	{
		const double X = Middle + FirstRow * Length + 0.5 * Rows + Row * Rows;
		if (X + Tail > Middle + 0.44 * Length)
		{
			break; // (the round-down at the stern is kept clear)
		}
		Asked.push_back({ X, -0.5 * Abreast, 0.0 });
		Asked.push_back({ X, 0.5 * Abreast, 0.0 });
	}
	// The highest thing over each foot, in one pass over the ship.
	std::vector<double> High(Asked.size() * Feet.size(), Nothing);
	for (size_t T = 0; T + 2 < Corners.size(); T += 3)
	{
		double P[3][3];
		bool bWhole = true;
		for (size_t C = 0; C < 3; ++C)
		{
			const size_t Of = Corners[T + C];
			bWhole = bWhole && Of < Points;
			for (size_t Axis = 0; bWhole && Axis < 3; ++Axis) { P[C][Axis] = At[Of * 3 + Axis] / Metre; }
		}
		if (!bWhole)
		{
			continue;
		}
		const double Twice = (P[1][0] - P[0][0]) * (P[2][1] - P[0][1]) - (P[2][0] - P[0][0]) * (P[1][1] - P[0][1]);
		if (std::fabs(Twice) < 1.0e-9)
		{
			continue; // (it stands on edge)
		}
		const double LeastX = std::min({ P[0][0], P[1][0], P[2][0] }), MostX = std::max({ P[0][0], P[1][0], P[2][0] });
		for (size_t S = 0; S < Asked.size(); ++S)
		{
			if (MostX < Asked[S].X - Nose || LeastX > Asked[S].X + Tail)
			{
				continue;
			}
			for (size_t F = 0; F < Feet.size(); ++F)
			{
				const double X = Asked[S].X + Feet[F][0], Y = Asked[S].Y + Feet[F][1];
				const double B = ((X - P[0][0]) * (P[2][1] - P[0][1]) - (P[2][0] - P[0][0]) * (Y - P[0][1])) / Twice;
				const double C = ((P[1][0] - P[0][0]) * (Y - P[0][1]) - (X - P[0][0]) * (P[1][1] - P[0][1])) / Twice;
				if (B >= 0.0 && C >= 0.0 && B + C <= 1.0)
				{
					double& Top = High[S * Feet.size() + F];
					Top = std::max(Top, P[0][2] + B * (P[1][2] - P[0][2]) + C * (P[2][2] - P[0][2]));
				}
			}
		}
	}
	std::vector<Spot> Out;
	for (size_t S = 0; S < Asked.size(); ++S)
	{
		const double Deck = High[S * Feet.size()];
		bool bClear = Deck > Nothing;
		for (size_t F = 1; bClear && F < Feet.size(); ++F) { bClear = std::fabs(High[S * Feet.size() + F] - Deck) < Level; }
		if (bClear)
		{
			Out.push_back({ Asked[S].X * Metre, Asked[S].Y * Metre, Deck * Metre });
		}
	}
	return Out;
}
