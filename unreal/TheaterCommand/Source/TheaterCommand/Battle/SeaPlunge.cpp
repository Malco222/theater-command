#include "Battle/SeaPlunge.h"

#include "Battle/FleetSpray.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace SeaPlunge
{
	namespace
	{
		constexpr double Rad = 3.14159265358979323846 / 180.0;
		/** Of the heights' own spread, held back from the rule that is fitted to them. */
		constexpr double Held = 1.0e-5;

		bool Throws(const SeaShow::ShipOut& Ship)
		{
			return Ship.bShown && Ship.Class != "ss" && (Ship.Doing == SeaShow::Fate::Line || Ship.Doing == SeaShow::Fate::Limping);
		}
		/** As HeavyWeather hands her to the spray. */
		FleetSpray::Hull HullOf(const SeaShow::ShipOut& Ship, double Long, const SeaShow::Show& Show)
		{
			FleetSpray::Hull H;
			H.Key = Ship.Key;
			H.Class = Ship.Class;
			H.Long = Long;
			H.Beam = Ship.Beam;
			H.Heading = Ship.Heading * Rad;
			H.Speed = Ship.Speed;
			H.OffBow = std::remainder(Show.WindFrom() - H.Heading, 360.0 * Rad);
			return H;
		}

		constexpr size_t N = Watch::From;
		/** The N shares of the last N heights that give the next, by the least squares over all that were kept; a little is held back,
		 * for a ride of few swells fits more rules than one. */
		std::array<double, N> RuleOf(const std::vector<double>& Y)
		{
			std::array<std::array<double, N + 1>, N> M{};
			for (size_t T = N; T < Y.size(); ++T)
				for (size_t I = 0; I < N; ++I)
				{
					for (size_t J = I; J < N; ++J) M[I][J] += Y[T - 1 - I] * Y[T - 1 - J];
					M[I][N] += Y[T - 1 - I] * Y[T];
				}
			double Trace = 0.0;
			for (size_t I = 0; I < N; ++I) Trace += M[I][I];
			for (size_t I = 0; I < N; ++I)
			{
				for (size_t J = 0; J < I; ++J) M[I][J] = M[J][I];
				M[I][I] += Held * Trace / static_cast<double>(N) + 1.0e-12;
			}
			// (positive and even: no rows need changing places)
			for (size_t K = 0; K < N; ++K)
				for (size_t I = K + 1; I < N; ++I)
				{
					const double F = M[I][K] / M[K][K];
					for (size_t J = K; J <= N; ++J) M[I][J] -= F * M[K][J];
				}
			std::array<double, N> Out{};
			for (size_t I = N; I-- > 0;)
			{
				double Sum = M[I][N];
				for (size_t J = I + 1; J < N; ++J) Sum -= M[I][J] * Out[J];
				Out[I] = Sum / M[I][I];
			}
			return Out;
		}
	}

	void Watch::Take(const SeaShow::Show& Show, double BattleT, const std::function<double(const SeaShow::ShipOut&)>& LongOf)
	{
		// (a leap of the clock, or another battle: what was seen before says nothing any more)
		const double Step = BattleT - LastT;
		if (Step <= 0.0 && Step > -1.0) return;
		if (Step < 0.0 || Step > 2.0 * Every)
		{
			Stems.clear();
			LookAt = BattleT;
		}
		for (; LookAt <= BattleT; LookAt += Every)
		{
			const double Share = Stems.empty() ? 1.0 : std::clamp((LookAt - LastT) / Step, 0.0, 1.0);
			for (const SeaShow::ShipOut& Ship : Show.Ships())
			{
				if (!Throws(Ship)) continue;
				const double Long = LongOf(Ship), Height = FleetSpray::StemZ(Long, Ship.Heave - Ship.Dived, Ship.SeaPitch);
				Stem& Hers = Stems[Ship.Key];
				if (LookAt - Hers.Seen > 1.5 * Every) Hers = Stem();
				Hers.Height.push_back(Hers.Height.empty() ? Height : Hers.Was + (Height - Hers.Was) * Share);
				if (Hers.Height.size() > Kept) Hers.Height.erase(Hers.Height.begin());
				Hers.Seen = LookAt;
				Foretell(Hers, Ship, Long, Show);
			}
		}
		for (const SeaShow::ShipOut& Ship : Show.Ships())
			if (const auto Hers = Stems.find(Ship.Key); Hers != Stems.end()) Hers->second.Was = FleetSpray::StemZ(LongOf(Ship), Ship.Heave - Ship.Dived, Ship.SeaPitch);
		LastT = BattleT;
	}

	void Watch::Foretell(Stem& Hers, const SeaShow::ShipOut& Ship, double Long, const SeaShow::Show& Show) const
	{
		Hers.bNext = false;
		if (Hers.Height.size() < Least) return;
		const FleetSpray::Hull Hull = HullOf(Ship, Long, Show);
		const double U = FleetSpray::WindFor(Show.WindSpeed(), false), Meets = FleetSpray::Encounter(U, Hull.Speed, Hull.OffBow);
		const int Force = FleetSpray::BeaufortOf(Show.WindSpeed(), false);
		if (Force < FleetSpray::BowOf(Hull.Class, Long).SheetFrom) return;
		const std::array<double, N> Rule = RuleOf(Hers.Height);
		std::array<double, N> Last{}; // (the newest first)
		for (size_t I = 0; I < N; ++I) Last[I] = Hers.Height[Hers.Height.size() - 1 - I];
		// (she throws once as she goes in: one that has begun is no longer to come)
		bool bRises = false;
		for (int K = 1; K <= static_cast<int>(Ahead / Every); ++K)
		{
			double Then = 0.0;
			for (size_t I = 0; I < N; ++I) Then += Rule[I] * Last[I];
			const FleetSpray::Sea Sea = FleetSpray::BowSea(Hull, -Then, Meets * (Last[0] - Then) / Every, Force, Hull.Class);
			if (Sea.bSheet && bRises)
			{
				Hers.bNext = true;
				Hers.Will = { Hers.Seen + (K - 0.3) * Every, Sea.Top };
				return;
			}
			bRises = bRises || Then > Last[0];
			std::copy_backward(Last.begin(), Last.end() - 1, Last.end());
			Last[0] = Then;
		}
	}

	bool Watch::Next(int Key, Sheet& Out) const
	{
		const auto Hers = Stems.find(Key);
		if (Hers == Stems.end() || !Hers->second.bNext) return false;
		Out = Hers->second.Will;
		return true;
	}
}
