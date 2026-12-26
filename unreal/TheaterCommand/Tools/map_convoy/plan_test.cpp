// An attack on a convoy by itself (Campaign/MapConvoy.h, PlanStrike): 3,000 of them on open water, convoys of three columns and of two,
// on ways that bend a little to either side. Every ship and escort is followed from the first torpedo until the last destroyer is back
// in her station: nobody comes within 1.1 map units of another (30 metres of water at the ships' scale is one), nobody jumps, the
// torpedo that is to miss passes through nobody, every charge goes off where a destroyer has been, and guns fire at a boat that is there.
// Usage: plan_test [how many convoys, 1500] [the first one's number, 1]
#include "Campaign/MapConvoy.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace Convoy = TheaterMapConvoy;

static long long Checks = 0, Faults = 0;
static void Check(bool bHolds, const char* What, uint32_t Own, double Time, double Is)
{
	++Checks;
	if (bHolds) { return; }
	if (++Faults <= 20) { std::printf("  FAULT: %s: convoy %u at %.1f s: %.2f\n", What, Own, Time, Is); }
}

/** How near two ships lie, by the lines of their keels. */
static double Gap(const Convoy::FLies& A, double LongA, const Convoy::FLies& B, double LongB)
{
	const Convoy::FSpot Way = Convoy::FSpot{ std::cos(B.Heads), std::sin(B.Heads) } * (0.5 * LongB * Convoy::Metre);
	return Convoy::Past(A, LongA, B.At - Way, B.At + Way);
}

int main(int Words, char** Word)
{
	const uint32_t Many = Words > 1 ? static_cast<uint32_t>(std::atoi(Word[1])) : 1500u, First = Words > 2 ? static_cast<uint32_t>(std::atoi(Word[2])) : 1u;
	int Laid = 0, Rises = 0, Rounds = 0;
	double Longest = 0.0, Nearest = 1e9, FirstCharge = 0.0, Miss = 1e9;
	for (uint32_t Own = First; Own < First + Many; ++Own)
	{
		for (int Broad = 0; Broad < 2; ++Broad)
		{
			const Convoy::FConvoy Form = Convoy::Form(Own, Broad == 1, true);
			const double Bends = (Convoy::Dice(Own, 7u) - 0.5) * 0.02;
			auto Middle = [Bends](double Time)
			{
				Convoy::FLies Out;
				Out.Heads = Bends * Time;
				Out.At = std::abs(Bends) < 1e-6 ? Convoy::FSpot{ Convoy::Pace * Time, 0.0 } : Convoy::FSpot{ Convoy::Pace / Bends * std::sin(Out.Heads), Convoy::Pace / Bends * (1.0 - std::cos(Out.Heads)) };
				return Out;
			};
			auto Station = [&](size_t Guard, double Time)
			{
				const Convoy::FLies Of = Middle(Time);
				return Convoy::Weaves(Of.At, Of.Heads, Form.Guard[Guard], static_cast<int>(Guard), Own, Time + 100.0);
			};
			const Convoy::FStrike Strike = Convoy::PlanStrike(Form, Own, Middle, Station, [](double, double) { return true; });
			if (!Strike.bLaid) { continue; }
			++Laid;
			Rises += Strike.bRises ? 1 : 0;
			Longest = std::max(Longest, Strike.Until);
			FirstCharge += Strike.Charges.front().Falls - Strike.HitAt;
			std::vector<Convoy::FLies> Was(Form.Guard.size());
			constexpr double Step = 0.2;
			for (double Time = 0.0; Time < Strike.Until; Time += Step)
			{
				struct FShip { Convoy::FLies Lies; double Long; };
				std::vector<FShip> Ships;
				const Convoy::FLies Of = Middle(Time);
				for (size_t K = 0; K < Form.Ships.size(); ++K)
				{
					const double Long = Convoy::LongOf(Form.Ships[K].Kind);
					if (static_cast<int>(K) == Strike.Marked && Time >= Strike.HitAt)
					{
						if (Time < Strike.UnderAt - 4.0) { Ships.push_back({ Convoy::Wrecked(Strike, Time).Lies, Long }); }
						continue;
					}
					Ships.push_back({ Convoy::Berthed(Of.At, Of.Heads, Form.Ships[K].Ahead, Form.Ships[K].Right), Long });
				}
				for (const Convoy::FTrack& Track : Strike.Tracks)
				{
					// (the one that is to miss: how far off everybody is as it runs)
					if (Track.bHits || Time < Track.Fires || Time > Track.Ends) { continue; }
					const Convoy::FSpot At = Track.From + (Track.To - Track.From) * ((Time - Track.Fires) / (Track.Ends - Track.Fires));
					for (const FShip& Ship : Ships)
					{
						const Convoy::FSpot Way = Convoy::FSpot{ std::cos(Ship.Lies.Heads), std::sin(Ship.Lies.Heads) } * (0.5 * Ship.Long * Convoy::Metre);
						const double Off = Convoy::Past(Convoy::FLies{ At, 0.0 }, 0.0, Ship.Lies.At - Way, Ship.Lies.At + Way);
						Miss = std::min(Miss, Off);
						Check(Off > 0.5, "the torpedo that is to miss goes through a ship", Own, Time, Off);
					}
				}
				for (size_t Guard = 0; Guard < Form.Guard.size(); ++Guard)
				{
					const Convoy::FLies Lies = Convoy::Escort(Strike, Guard, Time, Station(Guard, Time));
					if (Time > 0.0) { const double Went = Convoy::Size(Lies.At - Was[Guard].At) / Step; Check(Went < 1.05 * Convoy::Sprint, "an escort jumps, units a second", Own, Time, Went); }
					Was[Guard] = Lies;
					Ships.push_back({ Lies, Convoy::LongOf(Convoy::Destroyer) });
				}
				for (size_t I = 0; I < Ships.size(); ++I)
				{
					for (size_t J = I + 1; J < Ships.size(); ++J)
					{
						const double Off = Gap(Ships[I].Lies, Ships[I].Long, Ships[J].Lies, Ships[J].Long);
						Nearest = std::min(Nearest, Off);
						Check(Off > 0.8, "two ships are too near each other", Own, Time, Off);
					}
				}
			}
			for (const Convoy::FCharge& Charge : Strike.Charges)
			{
				double Near = 1e9;
				for (size_t Guard = 0; Guard < Form.Guard.size(); ++Guard) { Near = std::min(Near, Convoy::Size(Convoy::Escort(Strike, Guard, Charge.Falls, Station(Guard, Charge.Falls)).At - Charge.At)); }
				Check(Near < 6.0, "a charge goes off where nobody dropped it", Own, Charge.Falls, Near);
				Check(Charge.Falls > Strike.HitAt, "a charge before the torpedo", Own, Charge.Falls, Strike.HitAt);
			}
			for (const Convoy::FRound& Round : Strike.Rounds)
			{
				++Rounds;
				Check(Strike.bRises && Round.Fires > Strike.RisesAt && Round.Lands < Strike.RisesAt + Convoy::RollLasts, "a gun fires at nothing", Own, Round.Fires, Strike.RisesAt);
				Check(Convoy::Size(Round.At - Convoy::BoatAt(Strike, Round.Lands)) < 2.0, "a shell falls nowhere near", Own, Round.Lands, Convoy::Size(Round.At - Convoy::BoatAt(Strike, Round.Lands)));
			}
		}
	}
	const int All = static_cast<int>(Many) * 2;
	Check(Laid > 0.95 * All, "too few attacks find their way", 0u, 0.0, static_cast<double>(Laid) / All);
	Check(Rises > 0.25 * Laid && Rises < 0.45 * Laid, "too many or too few boats are blown up", 0u, 0.0, static_cast<double>(Rises) / std::max(Laid, 1));
	std::printf("%d of %d attacks laid, %d boats blown up and %d rounds fired at them; the longest %.1f s; the first charge %.1f s after the torpedo; nearest two ships %.2f, the torpedo that misses %.2f\n", Laid, All, Rises, Rounds, Longest, FirstCharge / std::max(Laid, 1), Nearest, Miss);
	std::printf("%lld checks, %lld faults\n", Checks, Faults);
	return Faults ? 1 : 0;
}
