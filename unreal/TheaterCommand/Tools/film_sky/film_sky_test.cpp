// Checks Battle/LandDome against Tools/film_sky's pictures: Tools/film_sky/make.sh check.
#include "Battle/LandDome.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

static int Faults = 0;
static void Check(bool bGood, const char* What)
{
	std::printf("%s %s\n", bGood ? "ok  " : "FAIL", What);
	Faults += bGood ? 0 : 1;
}

int main()
{
	using namespace LandDome;
	constexpr double Degree = 3.14159265358979323846 / 180.0;

	// The tool's ray for a place on the picture (film_sky.cpp, main): Up = 1 - V, the height 45 Up + 45 Up^2, the way
	// round from the sun, which stands at +y, clockwise from above.
	for (const bool bTurned : { false, true })
	{
		const Shape S = Make(bTurned);
		double Worst = 0.0, Lowest = 90.0, Highest = 0.0;
		for (const Shape::Point& P : S.Points)
		{
			const double Up = 1.0 - P.V, High = (45.0 * Up + 45.0 * Up * Up) * Degree, Round = (bTurned ? -P.U : P.U) * 360.0 * Degree;
			const double X = std::sin(Round) * std::cos(High), Y = std::cos(Round) * std::cos(High), Z = std::sin(High);
			Worst = std::max(Worst, std::hypot(X - P.X, Y - P.Y, Z - P.Z));
			Lowest = std::min(Lowest, High / Degree);
			Highest = std::max(Highest, High / Degree);
		}
		Check(Worst < 1e-5, bTurned ? "the picture the other way round lies where the tool drew it, mirrored about the sun" : "every corner of the dome shows what the tool drew there");
		Check(Lowest < 1e-3 && Highest > 90.0 - 1e-3, "from the horizon to overhead");
		Check(S.Triangles.size() / 3 <= 13000, "no more than 13,000 triangles");
		bool bAll = true;
		for (const int T : S.Triangles) bAll = bAll && T >= 0 && T < static_cast<int>(S.Points.size());
		Check(bAll, "each triangle's corners are there");
		// (between the rings the picture is read along a straight line: how far a dot is off by that)
		double Off = 0.0;
		for (int K = 0; K < 480; ++K)
		{
			const double Up = K / 480.0, Low = std::floor(Up * 48.0) / 48.0, Share = Up * 48.0 - std::floor(Up * 48.0);
			Off = std::max(Off, std::abs(HeightAt(Up) - (HeightAt(Low) + (HeightAt(Low + 1.0 / 48.0) - HeightAt(Low)) * Share)));
		}
		Check(Off < 0.05, "and between them within a twentieth of a degree");
	}
	bool bBack = true;
	for (double H = 0.0; H <= 90.0; H += 1.5) bBack = bBack && std::abs(HeightAt(UpAt(H)) - H) < 1e-9;
	Check(bBack, "a height's row and back");

	Check(KindOf(true, 0.9, 50.0) == Kind::Deck && KindOf(true, 0.2, 10.0) == Kind::Deck, "a closed day has the deck, whatever the sun");
	Check(KindOf(false, 0.2, 50.0) == Kind::Fair && KindOf(false, 0.5, 50.0) == Kind::Towers, "a fair day small clouds, a fuller one towers");
	Check(KindOf(false, 0.1, 50.0, true) == Kind::Dry && KindOf(false, 0.1, 12.0, true) == Kind::Dry && KindOf(true, 0.9, 50.0, true) == Kind::Deck && KindOf(false, 0.5, 50.0, true) == Kind::Towers && !std::strcmp(NameOf(Kind::Dry), "Dry"),
		"a desert's fair day its thin streaks, its cloudy days as elsewhere");
	Check(KindOf(false, 0.5, 12.0) == Kind::Low && !std::strcmp(NameOf(Kind::Low), "Low"), "a low sun its own picture");

	const Ink Noon = InksOf(Kind::Towers, 55.0, 0.0), Dusk = InksOf(Kind::Low, 8.0, 0.0), Dull = InksOf(Kind::Towers, 55.0, 1.0), Deck = InksOf(Kind::Deck, 55.0, 1.0);
	Check(Dusk.Sun[2] / Dusk.Sun[0] < 0.7 && Noon.Sun[2] / Noon.Sun[0] > 0.9, "a low sun lights them warm, a high one white");
	Check(Noon.Sky[2] > 1.3 * Noon.Sky[0] && Deck.Sky[2] < 1.15 * Deck.Sky[0], "their shade blue on a fair day, grey under a deck");
	Check(Dull.Sun[0] < Noon.Sun[0], "duller as the sky closes");
	Check(TurnAt(0.0, false) == 0.0 && std::abs(TurnAt(600.0, false) - 5.0) < 1e-9 && TurnAt(1e6, false) <= MostTurn && TurnAt(600.0, true) == -5.0, "half a degree a minute, never far from the sun");
	std::printf(Faults ? "%d FAULTS\n" : "all good\n", Faults);
	return Faults ? 1 : 0;
}
