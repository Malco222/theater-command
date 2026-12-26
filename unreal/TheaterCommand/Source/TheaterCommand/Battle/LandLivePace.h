#pragma once

#include <algorithm>
#include <cmath>

/**
 * When a live ground battle's rules are asked for their next piece, and up to when (FLandLive's thread). Plain C++, so
 * the cloud tests it without Unreal (Tools/land_live/pace.sh).
 *
 * The rules fight in whole steps of a tenth of a battle second (DT, src/battle/core/types.ts), and TC.landTo rounds what
 * it is asked for to the nearest. Asked for less than half a step it fights nothing, and answers a piece with nothing in
 * it. The thread asked as soon as it was behind by anything at all, and again at once: so half of all the time, from the
 * moment the picture had moved on until half a step was due, it made pieces with nothing in them, some 2,000 a second in
 * the cloud. The game thread takes one a frame, so they piled up before the real ones, and the picture then waited on
 * them: its clock held, and up to 12 ms of a frame went on reading them.
 * On the Mac, 22 December 2026, taking in the pieces was 5 to 9 ms of every frame at Vinnitsa and Tula, and the battle ran
 * at x3 where x4 was asked. (How much of that these pieces were is for the Mac to say: "-TheaterLandEmptyPieces" against
 * none, the jobs line's LandPumpLive and battle seconds a real second.)
 */
namespace LandLivePace
{
	/** One step of the rules, battle seconds (DT, src/battle/core/types.ts). */
	constexpr double Step = 0.1;
	/** The most asked for in one call, so an order given meanwhile waits no longer than that. */
	constexpr double Most = 0.5;

	/** Whether a step is due: the rules have fought to Fought and are wanted at Target. bEmpty: asked as soon as they are
	 * behind at all, as before 22 December ("-TheaterLandEmptyPieces", to measure one against the other). */
	inline bool Due(double Fought, double Target, bool bEmpty = false)
	{
		return bEmpty ? Fought + 1e-6 < Target : Fought + 0.5 * Step <= Target;
	}

	/** Up to when they are asked to fight, a step being due. */
	inline double To(double Fought, double Target)
	{
		return std::min(Target, Fought + Most);
	}

	// ---- A battle too big for the speed it is watched at (26 December 2026) ----
	//
	// At x4 a battle second lasts half a real one. Tula on the Mac, 22 December, 28 units: the rules took 500 to 600 ms
	// over one, their lead of ten battle seconds ran down to nothing, and the battle ran at x3.7. The biggest campaign
	// battles hold twice as many units (Bryansk, 56: 220 to 365 ms in the cloud, whose machine is about twice the Mac's
	// speed at this). Behind them the picture then moves on by half a second, stands till the next piece is in, and moves on
	// again, about three times a second. Two cures, which work together: the drawn men are moved on every other step only
	// while the rules are short of time (Stride), and what is still missing is taken off the pace evenly (Ease).

	/** What the drill's wide stride leaves of the rules' time, about (Tools/land_live/wide-check.ts and Bryansk, 57 to 71 %). */
	constexpr double WideShare = 0.65;

	/** How many steps at a time the drawn men are moved on (TC.landTo's stride, Drill.wide in src/battle/land/drill.ts: the
	 * fight itself is the same to the letter): two while the rules take more of the time there is than they ought, at a
	 * speed above x1. Kept by the rules' thread. */
	struct Stride
	{
		/** Real milliseconds the rules take over a battle second now, smoothed over about three of them; none yet: 0. */
		double Ms = 0.0;
		bool bWide = false;

		/** The stride of the next piece. RoomMs: the real milliseconds a battle second lasts at the speed asked; 0: leave
		 * the men as they are (x1, a pause, or the switch off). bAlways: wide at any size of battle (to measure). */
		int Next(double RoomMs, bool bAlways = false)
		{
			// (wide past seven tenths of the room; back once a plain stride would do with six)
			const bool bWas = bWide;
			bWide = RoomMs > 0.0 && (bAlways || Ms > (bWas ? 0.6 * WideShare : 0.7) * RoomMs);
			if (bWide != bWas) Ms *= bWide ? WideShare : 1.0 / WideShare;
			return bWide ? 2 : 1;
		}

		/** A piece of so many battle seconds took so many real milliseconds. */
		void Took(double PieceMs, double Seconds)
		{
			if (Seconds < 0.5 * Step) return;
			const double Now = PieceMs / Seconds;
			Ms = Ms > 0.0 ? Ms + (Now - Ms) * (1.0 - std::exp(-Seconds / 3.0)) : Now;
		}
	};

	/**
	 * The screen's clock when what is decided runs short: it slows to the pace the rules can hold, and picks up again as
	 * they get ahead, in place of running at full pace into the end of what is decided and standing there.
	 */
	struct Ease
	{
		/** Real seconds' worth of decided battle, at the speed asked, under which the clock begins to slow. */
		static constexpr double Room = 1.25;
		/** The least share of the pace it slows to while anything decided is left, and how long it takes to change, real seconds. */
		static constexpr double Least = 0.15, Takes = 0.5;
		/** The share of the pace asked that it runs at. */
		double Share = 1.0;

		/** The battle seconds to move on this frame, where Asked would be the full pace's; Left: decided and not yet shown. */
		double Give(double Left, double Asked, double Real)
		{
			if (Asked <= 0.0 || Real <= 0.0) return Asked;
			const double Want = std::clamp(Left * Real / (Asked * Room), Least, 1.0);
			Share += (Want - Share) * (1.0 - std::exp(-Real / Takes));
			// (at the full pace again it is the full pace to the bit)
			if (Want >= 1.0 && Share > 0.99) Share = 1.0;
			return Share >= 1.0 ? Asked : Asked * Share;
		}

		void Rest() { Share = 1.0; }
	};

	/** What the clock was asked for and what it gave, for the log: a stand is a run of frames that moved on by less than a
	 * tenth of what they were asked. */
	struct Tally
	{
		double Asked = 0.0, Given = 0.0, StoodMs = 0.0, LongestMs = 0.0, Now = 0.0;
		int Stands = 0;

		void Frame(double AskedNow, double GivenNow, double Real)
		{
			if (AskedNow <= 0.0) { Now = 0.0; return; }
			Asked += AskedNow;
			Given += GivenNow;
			if (GivenNow >= 0.1 * AskedNow) { Now = 0.0; return; }
			Stands += Now == 0.0;
			Now += Real * 1000.0;
			StoodMs += Real * 1000.0;
			LongestMs = std::max(LongestMs, Now);
		}

		/** Begins the next stretch of the log (a stand under way goes on into it). */
		void Clear() { Asked = Given = StoodMs = LongestMs = 0.0; Stands = 0; }
	};
}
