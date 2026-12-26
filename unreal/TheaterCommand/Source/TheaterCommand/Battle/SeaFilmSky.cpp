#include "Battle/SeaFilmSky.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace SeaFilmSky
{
	namespace
	{
		/** A number from 0 to 1 out of the battle's seed, another for each Which (splitmix64). */
		double Roll(uint64_t Seed, uint64_t Which)
		{
			uint64_t Z = Seed + (Which + 1) * 0x9E3779B97F4A7C15ull;
			Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
			Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
			Z ^= Z >> 31;
			return static_cast<double>(Z >> 11) * (1.0 / 9007199254740992.0);
		}

		double Soft(double From, double To, double At)
		{
			const double T = std::clamp((At - From) / (To - From), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}

		/** What the camera's film curve makes of a light (ACES fitted, at the battle's 1.58), linear. */
		double Shown(double Light)
		{
			const double X = 1.58 * std::max(Light, 0.0);
			return X * (2.51 * X + 0.03) / (X * (2.43 * X + 0.59) + 0.14);
		}
	}

	double DeckChance(double Latitude, double Wind)
	{
		// (the northern sea routes lie under grey more days than not; the trade winds blow under scattered towers)
		const double Place = 0.12 + 0.36 * Soft(22.0, 52.0, std::abs(Latitude));
		const double Blow = 0.5 + 0.5 * Soft(2.0, 6.0, Wind) + 0.35 * Soft(9.0, 14.0, Wind);
		return std::clamp(Place * Blow, 0.0, 0.65);
	}

	Day Under(LandDome::Kind Picture, bool bTurned, double SunUp)
	{
		Day Out;
		Out.Picture = Picture;
		Out.bTurned = bTurned;
		double Overcast = 0.0;
		auto Mirrored = [&Out](double R, double G, double B, double Falls) { Out.Over[0] = R; Out.Over[1] = G; Out.Over[2] = B; Out.Falls = Falls; };
		switch (Picture)
		{
		case LandDome::Kind::Fair:
		case LandDome::Kind::Dry: // (none over the sea by chance)
			Out.ShadeCover = 0.30;
			break;
		case LandDome::Kind::Towers:
			Overcast = 0.35; Out.Above = 0.95; Out.Horizon = 0.88; Out.ShadeCover = 0.48;
			Mirrored(0.52, 0.51, 0.49, 0.10);
			break;
		case LandDome::Kind::Low:
			Overcast = 0.2; Out.Above = 0.9; Out.Horizon = 0.85; Out.ShadeCover = 0.36;
			Mirrored(0.58, 0.54, 0.50, 0.10);
			break;
		case LandDome::Kind::Deck:
			Overcast = 1.0; Out.Sun = 0.42; Out.Horizon = 0.6;
			Mirrored(0.58, 0.57, 0.54, 0.14);
			break;
		}
		Out.Unlit = 0.7 * Out.Sun + 0.3 * Out.Above;
		Out.Inks = LandDome::InksOf(Picture, SunUp, Overcast);
		if (Picture == LandDome::Kind::Deck)
		{
			// (land's deck, as much darker as the light under it is here)
			for (double& C : Out.Inks.Sun) { C *= 0.78; }
			for (double& C : Out.Inks.Sky) { C *= 0.72; }
		}
		return Out;
	}

	Day ByChance(uint64_t Seed, double Latitude, double SunUp, double Wind)
	{
		const double Chance = DeckChance(Latitude, Wind), Few = 0.40 - 0.25 * Soft(22.0, 52.0, std::abs(Latitude));
		Day Out = Told(Seed, Roll(Seed, 0) < Chance, Roll(Seed, 1) < Few ? 0.2 : 0.5, SunUp);
		char Line[160];
		std::snprintf(Line, sizeof(Line), "by chance: a closed deck %.0f times in 100 at %.0f degrees of latitude in a wind of %.0f m/s", 100.0 * Chance, std::abs(Latitude), Wind);
		Out.Why = Line;
		return Out;
	}

	Day Told(uint64_t Seed, bool bDeck, double Cover, double SunUp)
	{
		return Under(LandDome::KindOf(bDeck, Cover, SunUp), Roll(Seed, 2) < 0.5, SunUp);
	}

	double Dimmed(double Pixel, double Share)
	{
		const double V = std::clamp(Pixel, 0.0, 0.999), Linear = V <= 0.04045 ? V / 12.92 : std::pow((V + 0.055) / 1.055, 2.4);
		// (the light that shows so: the curve solved for its one root above 0)
		const double A = 2.43 * Linear - 2.51, B = 0.59 * Linear - 0.03, C = 0.14 * Linear;
		const double Light = (-B - std::sqrt(std::max(B * B - 4.0 * A * C, 0.0))) / (2.0 * A) / 1.58;
		const double Less = std::clamp(Shown(Light * std::max(Share, 0.0)), 0.0, 1.0);
		return Less <= 0.0031308 ? 12.92 * Less : 1.055 * std::pow(Less, 1.0 / 2.4) - 0.055;
	}
}
