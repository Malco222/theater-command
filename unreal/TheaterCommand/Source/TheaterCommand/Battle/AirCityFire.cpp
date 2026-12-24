#include "Battle/AirCityFire.h"

#include <algorithm>
#include <cmath>

namespace AirCityFire
{
	void City::Begin(uint32_t InSeed, const Tune& InTune)
	{
		How = InTune;
		Seed = InSeed;
		Thrown = 0;
		Saved = 0.0;
		Lit.clear();
		// (the first fire comes early or late in the raid's bombs, never on the first alone)
		Full = 0.3 + 0.7 * Throw();
	}

	double City::Throw()
	{
		// (one number of 0 to 1 a call, the same on every machine: the seed and the count of calls, mixed)
		uint32_t H = Seed * 2654435761u + (++Thrown) * 0x9E3779B9u;
		H ^= H >> 16;
		H *= 0x85EBCA6Bu;
		H ^= H >> 13;
		H *= 0xC2B2AE35u;
		H ^= H >> 16;
		return static_cast<double>(H) / 4294967296.0;
	}

	const Fire* City::Struck(double Air, double X, double Y, double Kilograms, const std::string& Ground)
	{
		const double Share = Ground == "town" ? How.Town : Ground == "woods" ? How.Woods : 0.0;
		if (Share <= 0.0 || static_cast<int>(Lit.size()) >= How.Most || !std::isfinite(X) || !std::isfinite(Y) || !std::isfinite(Air))
		{
			return nullptr;
		}
		Saved += Share * std::clamp(Kilograms / 250.0, 0.2, 4.0) * (1.0 - static_cast<double>(Lit.size()) / How.Most);
		if (Saved < Full)
		{
			return nullptr;
		}
		for (const Fire& F : Lit)
		{
			if (std::hypot(F.X - X, F.Y - Y) < How.Apart)
			{
				return nullptr; // (too near one that burns: what is saved stays for the next bomb)
			}
		}
		// (what was saved past the mark is let go, so a stick held off by one fire never lights the next street all at once)
		Saved = 0.0;
		Full = 0.6 + 0.8 * Throw();
		Fire New;
		New.Number = static_cast<int>(Lit.size());
		New.X = X;
		New.Y = Y;
		New.LitAt = Air + How.AfterLeast + (How.AfterMost - How.AfterLeast) * Throw();
		// (many small ones and a few great ones)
		const double Big = Throw();
		New.Across = How.AcrossLeast + (How.AcrossMost - How.AcrossLeast) * Big * Big;
		Lit.push_back(New);
		return &Lit.back();
	}
}
