// THE SEA BATTLE'S FILM SKY, held without the engine (Battle/SeaFilmSky; release 2, the row "seaclouds"): which of the land
// battle's four pictures hangs over a battle, how often each, and how much of a clear day's light it leaves on the sea, the
// ships and the foam. Built by run_weather.sh with g++ and with clang.
#include "Battle/SeaFilmSky.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

namespace
{
	int Checked = 0, Failed = 0;

	void Check(const std::string& What, bool bOk, const std::string& Seen = "")
	{
		++Checked;
		Failed += bOk ? 0 : 1;
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Seen.empty() ? "" : ": ", Seen.c_str());
	}

	std::string Of(double A, double B) { char T[64]; std::snprintf(T, sizeof(T), "%.3f, %.3f", A, B); return T; }

	constexpr LandDome::Kind All[] = { LandDome::Kind::Fair, LandDome::Kind::Towers, LandDome::Kind::Low, LandDome::Kind::Deck, LandDome::Kind::Dry };

	/** How many of so many battles have each sky, and how many of them the other way round. */
	struct Tally
	{
		std::array<int, 4> Skies{};
		int Turned = 0;
	};
	constexpr int Battles = 20000;
	Tally Fought(double Latitude, double SunUp, double Wind)
	{
		Tally Out;
		for (int K = 0; K < Battles; ++K)
		{
			const SeaFilmSky::Day D = SeaFilmSky::ByChance(0x51EA0000ull + static_cast<uint64_t>(K), Latitude, SunUp, Wind);
			++Out.Skies[static_cast<size_t>(D.Picture)];
			Out.Turned += D.bTurned ? 1 : 0;
		}
		return Out;
	}
	double Share(const Tally& T, LandDome::Kind K) { return static_cast<double>(T.Skies[static_cast<size_t>(K)]) / Battles; }

	void Chances()
	{
		const Tally North = Fought(58.0, 30.0, 11.0), South = Fought(8.0, 55.0, 7.0);
		const double Deck = Share(North, LandDome::Kind::Deck), Tropic = Share(South, LandDome::Kind::Deck);
		Check("a closed deck comes as often as DeckChance says, north", std::fabs(Deck - SeaFilmSky::DeckChance(58.0, 11.0)) < 0.015, Of(Deck, SeaFilmSky::DeckChance(58.0, 11.0)));
		Check("and near the line", std::fabs(Tropic - SeaFilmSky::DeckChance(8.0, 7.0)) < 0.015, Of(Tropic, SeaFilmSky::DeckChance(8.0, 7.0)));
		Check("grey over the northern sea far more often than over the Pacific's", Deck > 2.5 * Tropic, Of(Deck, Tropic));
		Check("the towers stand over most battles near the line", Share(South, LandDome::Kind::Towers) > 0.45, Of(Share(South, LandDome::Kind::Towers), Share(South, LandDome::Kind::Fair)));
		Check("every sky is seen somewhere", Share(North, LandDome::Kind::Fair) > 0.02 && Share(South, LandDome::Kind::Fair) > 0.1 && Share(Fought(58.0, 13.0, 8.0), LandDome::Kind::Low) > 0.1);
		Check("half of them the other way round", std::abs(North.Turned - Battles / 2) < Battles / 50, std::to_string(North.Turned));
		Check("south of the line as north of it", SeaFilmSky::DeckChance(-41.0, 8.0) == SeaFilmSky::DeckChance(41.0, 8.0));
		bool bHeld = true, bMore = true;
		for (double Wind = 0.0; Wind <= 40.0; Wind += 0.5)
		{
			for (double Latitude = 0.0; Latitude <= 80.0; Latitude += 2.0)
			{
				const double Is = SeaFilmSky::DeckChance(Latitude, Wind);
				bHeld = bHeld && Is >= 0.0 && Is <= 0.65;
				bMore = bMore && SeaFilmSky::DeckChance(Latitude, Wind + 0.5) >= Is && SeaFilmSky::DeckChance(Latitude + 2.0, Wind) >= Is;
			}
		}
		Check("never sure of a deck, and never less of one for more wind or farther north", bHeld && bMore);
		const SeaFilmSky::Day One = SeaFilmSky::ByChance(77, 51.0, 28.0, 9.0), Again = SeaFilmSky::ByChance(77, 51.0, 28.0, 9.0);
		Check("the same battle has the same sky each time it is watched", One.Picture == Again.Picture && One.bTurned == Again.bTurned && One.Why == Again.Why, One.Why);
	}

	void Lights()
	{
		for (const LandDome::Kind K : All)
		{
			const std::string Name = LandDome::NameOf(K);
			const SeaFilmSky::Day D = SeaFilmSky::Under(K, false, 32.0);
			Check(Name + ": it leaves some light and never adds any", D.Sun > 0.3 && D.Sun <= 1.0 && D.Above > 0.5 && D.Above <= 1.0 && D.Horizon > 0.5 && D.Horizon <= 1.0, Of(D.Sun, D.Horizon));
			Check(Name + ": what no lamp lights is dimmed between the sun's share and the sky's", D.Unlit >= std::min(D.Sun, D.Above) - 1e-9 && D.Unlit <= std::max(D.Sun, D.Above) + 1e-9, Of(D.Unlit, D.Above));
			Check(Name + ": its shade is a cumulus day's, or none under a closed deck", K == LandDome::Kind::Deck ? D.ShadeCover == 0.0 : D.ShadeCover >= 0.25 && D.ShadeCover <= 0.5, Of(D.ShadeCover, 0.0));
			bool bLit = true;
			for (int C = 0; C < 3; ++C) { bLit = bLit && D.Inks.Sun[C] >= 0.0 && D.Inks.Sun[C] < 4.0 && D.Inks.Sky[C] > 0.0 && D.Inks.Sky[C] < 2.0; }
			Check(Name + ": its inks are lights", bLit, Of(D.Inks.Sun[0], D.Inks.Sky[0]));
			// (a clear sky higher up has some fifth of the light over the horizon: under clouds the sea is grey, not black)
			bool bGrey = D.Falls > 0.05 && D.Falls < 0.5;
			for (const double C : D.Over) { bGrey = bGrey && C > 0.3 && C < 0.7; }
			Check(Name + ": the water mirrors the clouds, more light than a clear sky and less than the horizon", bGrey && std::fabs(D.Over[0] - D.Over[2]) < 0.1, Of(D.Over[1], D.Falls));
		}
		const SeaFilmSky::Day Fair = SeaFilmSky::Under(LandDome::Kind::Fair, false, 40.0), Deck = SeaFilmSky::Under(LandDome::Kind::Deck, false, 40.0);
		Check("a fair day's light is a clear day's", Fair.Sun == 1.0 && Fair.Above == 1.0 && Fair.Horizon == 1.0 && Fair.Unlit == 1.0);
		Check("under a deck foam and spray lose a third and more", Deck.Unlit < 0.67, Of(Deck.Unlit, Deck.Sun));
		Check("a told deck is a deck", SeaFilmSky::Told(5, true, 0.9, 30.0).Picture == LandDome::Kind::Deck);
		Check("a told day of few clouds is a fair one", SeaFilmSky::Told(5, false, 0.2, 45.0).Picture == LandDome::Kind::Fair);
	}

	void Dims()
	{
		bool bSame = true, bLess = true;
		for (double P = 0.02; P < 0.96; P += 0.02)
		{
			bSame = bSame && std::fabs(SeaFilmSky::Dimmed(P, 1.0) - P) < 1e-6;
			bLess = bLess && SeaFilmSky::Dimmed(P, 0.6) < P && SeaFilmSky::Dimmed(P, 0.3) < SeaFilmSky::Dimmed(P, 0.6) && SeaFilmSky::Dimmed(P, 0.3) > 0.0;
		}
		Check("the horizon on the screen: with all of its light, as it was", bSame);
		Check("with less of it, darker, and never black", bLess);
		const double Grey = SeaFilmSky::Dimmed(221.0 / 255.0, 0.6);
		Check("today's pale horizon under a deck is a light grey", Grey > 0.70 && Grey < 0.84, Of(Grey * 255.0, 221.0));
		Check("no light, no picture; a wrong pixel is held", SeaFilmSky::Dimmed(0.8, 0.0) <= 1e-9 && SeaFilmSky::Dimmed(7.0, 1.0) <= 1.0 && SeaFilmSky::Dimmed(-1.0, 1.0) < 0.01);
	}
}

int main()
{
	Chances();
	Lights();
	Dims();
	std::printf("sea_film_sky_test: %d checks, %d failed\n", Checked, Failed);
	return Failed == 0 ? 0 : 1;
}
