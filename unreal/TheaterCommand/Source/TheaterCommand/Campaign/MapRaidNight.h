#pragma once

#include "Campaign/MapRaid.h"

/**
 * (Release 2, tc.Map.TrueRaid with tc.Look.NightRaid; Brian, 23 December 2026: "i want this to look like a 3d movie
 * production".) THE SAME RAID BY NIGHT. A burning town lit nothing: its flames were stickers on dark houses, and the
 * searchlights were short fat torches among the roofs. What a war film has of such a night is light, and all of it comes
 * from the raid: flares that hang over the town before the first bomb and show it, the flash of each bomb on the walls
 * round it, fires that light their streets and the smoke over them, a bomber on fire that lights the fields she falls
 * toward, and the light guns' tracer, which climbs in strings out of the dark, bends and goes out.
 *
 * Plain numbers without Unreal, as MapRaid.h has them, in the raid's own frame and its share of time. The lamps are the
 * engine's own point lights without shadows: at most `MostLamps`, and none but while a raid by night is flown near by.
 */
namespace TheaterMapRaid
{
	/** One of the night's lamps: where, how strong (candela, a map unit being ten centimetres), how far it reaches, and its colour. */
	struct FLamp
	{
		FSpot At;
		double Candela = 0.0, Reach = 0.0;
		double Red = 1.0, Green = 1.0, Blue = 1.0;
	};
	constexpr int MostLamps = 8;

	// ---- The flares. The first bombers drop them before they drop anything else: they catch one after another over the
	// town, drift down under small parachutes with a thread of smoke over each, and gutter out as the fires take over.
	constexpr int Flares = 6;
	constexpr double FlareBurns = 5.6; // seconds
	inline double FlareLit(const FPlan& P, int Which) { return P.FirstLands - (1.55 - 0.16 * Which) / Lasts; }
	/** How bright one burns now, 0 to 1. (At: where it hangs; Aged: how many seconds it has.) */
	inline double Flare(const FPlan& P, uint32_t Seed, int Which, double Share, double Town, FSpot& At, double& Aged)
	{
		Aged = (Share - FlareLit(P, Which)) * Lasts;
		if (Aged <= 0.0 || Aged >= FlareBurns) { return 0.0; }
		const uint32_t Own = Seed * 131u + 1511u + static_cast<uint32_t>(Which) * 29u;
		const double Out = 0.62 * Town * std::sqrt((Which + 0.5) / Flares), A = 2.39996 * Which + 6.2832 * Dice(Seed, 91u);
		At = FSpot{ P.Leg + Out * std::cos(A), Out * std::sin(A), 0.80 * P.High - 0.72 * Aged + 0.9 * (Dice(Own, 2u) - 0.5) };
		// (magnesium: it sputters)
		const double Sputter = 0.86 + 0.09 * std::sin(Aged * 23.0 + 6.0 * Dice(Own, 3u)) + 0.05 * std::sin(Aged * 41.0 + 6.0 * Dice(Own, 4u));
		return Smooth(0.0, 0.18, Aged) * (1.0 - Smooth(0.62 * FlareBurns, FlareBurns, Aged)) * Sputter;
	}

	// ---- The light guns. Each battery stands at the edge of the houses, keeps its own time, fires for a second or so and
	// rests. Its rounds climb after the bombers, fall short of them, bend over and burn out: every one is seen from the gun
	// to its end, and where it is follows from the raid's clock alone, so that a moment is the same picture every time.
	constexpr int MostBatteries = 8;
	constexpr double RoundBurns = 1.25; // seconds
	inline int Batteries(int Flak) { return Flak >= 3 ? 8 : Flak == 2 ? 6 : Flak == 1 ? 4 : 0; }
	struct FBattery
	{
		double Angle = 0.0, Cycle = 0.0, Fires = 0.0, Starts = 0.0, Every = 0.0; // where round the town, and its time: so many seconds from burst to burst, so many of firing, so many between rounds
		bool bRed = false;
	};
	inline FBattery Battery(uint32_t Seed, int Which, int Of)
	{
		const uint32_t Own = Seed * 173u + 907u + static_cast<uint32_t>(Which) * 41u;
		FBattery B;
		B.Angle = 6.2832 * (Which + 0.5 * (Dice(Own, 1u) - 0.5) + 0.5) / std::max(Of, 1);
		B.Cycle = 1.9 + 1.1 * Dice(Own, 2u);
		B.Fires = 0.85 + 0.55 * Dice(Own, 3u);
		B.Starts = B.Cycle * Dice(Own, 4u);
		B.Every = 0.095 + 0.03 * Dice(Own, 5u);
		B.bRed = Which % 4 == 3;
		return B;
	}
	constexpr double GunsFrom = 0.27, GunsTo = 0.70; // (as shares of the raid)
	/**
	 * The rounds of one battery that are in the air: `Round(at, points, bright, last)`; Foot is where it stands (its Z the
	 * ground there, measured as the raid's own heights are). Last: it is going out.
	 */
	template <class TRound>
	void Tracer(const FPlan& P, uint32_t Seed, int Which, int Of, double Share, const FSpot& Foot, TRound&& Round)
	{
		const FBattery B = Battery(Seed, Which, Of);
		const double Now = Share * Lasts;
		const int Newest = static_cast<int>(std::floor(Now / B.Every)), Oldest = static_cast<int>(std::ceil((Now - RoundBurns) / B.Every));
		for (int K = Oldest; K <= Newest; ++K)
		{
			const double Fired = K * B.Every, Then = Fired / Lasts, Age = Now - Fired;
			if (Then < GunsFrom || Then > GunsTo || Age < 0.0 || Age >= RoundBurns) { continue; }
			const double Beat = std::fmod(Fired + B.Starts, B.Cycle);
			if (Beat > B.Fires) { continue; }
			// (it shoots at the leader as he was then, a little behind him, and swings through him while the burst lasts)
			const uint32_t Own = Seed * 57u + static_cast<uint32_t>(Which) * 7919u + static_cast<uint32_t>(K);
			const FPose Leader = Flown(P, 0, std::min(std::max(Then, 0.02), 0.98));
			const double Swing = (Beat / B.Fires - 0.5) * 7.0 + 3.0 * (Dice(Seed + Which, 7u) - 0.5) - 1.5;
			const FSpot Mark{ Leader.At.X + Swing + 0.35 * (Dice(Own, 1u) - 0.5), Leader.At.Y + 2.5 * (Dice(Seed + 3u * Which, 8u) - 0.5) + 0.35 * (Dice(Own, 2u) - 0.5), Leader.At.Z + 0.5 * (Dice(Own, 3u) - 0.5) };
			FSpot To = Mark - Foot;
			// (never flatter than some thirty degrees: over the roofs, not along the streets)
			const double Level = std::sqrt(To.X * To.X + To.Y * To.Y), Least = 0.62 * std::min(Level, 16.0);
			if (Level > 16.0) { To.X *= 16.0 / Level; To.Y *= 16.0 / Level; }
			To.Z = std::max(To.Z, Least);
			const double Far = Size(To);
			if (Far < 0.5) { continue; }
			const FSpot Aim = To * (1.0 / Far);
			// It slows as it climbs, and falls away at the end.
			const double Speed = 16.5, Slows = 0.42;
			const double Gone = Speed * (Age - Slows * Age * Age * 0.5), Pace = Speed * (1.0 - Slows * Age), Drop = 1.05 * Age * Age;
			const FSpot At{ Foot.X + Aim.X * Gone, Foot.Y + Aim.Y * Gone, Foot.Z + 0.35 + Aim.Z * Gone - Drop };
			const FSpot Way{ Aim.X * Pace, Aim.Y * Pace, Aim.Z * Pace - 2.1 * Age };
			const double Speeds = std::max(Size(Way), 0.01), Dies = Smooth(0.72 * RoundBurns, RoundBurns, Age);
			Round(At, Way * (1.0 / Speeds), (1.0 - 0.85 * Dies) * Smooth(0.0, 0.03, Age), Age > RoundBurns - 0.07);
		}
	}

	// ---- What the raid lights.
	/** A fire's own unrest: about a fifth up and down, and never a beat that can be counted. */
	inline double Flickers(double Now, double Own) { return 1.0 + 0.10 * std::sin(Now * 9.1 + Own) + 0.07 * std::sin(Now * 14.7 + 2.3 * Own) + 0.05 * std::sin(Now * 23.9 + 0.7 * Own); }
	/** How bright a bomb's flash is on what stands round it, at so many seconds. */
	inline double Flash(double Age) { return Age < 0.0 || Age > 0.55 ? 0.0 : (Age < 0.05 ? 1.0 : std::exp(-(Age - 0.05) * 8.5)) * (1.0 - Smooth(0.42, 0.55, Age)); }
}
