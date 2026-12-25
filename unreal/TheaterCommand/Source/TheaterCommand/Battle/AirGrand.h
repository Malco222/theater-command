#pragma once

// The big shots of an air battle (AIR-SCENE.md item 183; the row "flyGrandOpen"): the opening shows how much there is of
// it. Two of them in the raid's own first shot, in place of the one from behind and above its last three:
//  1. The armada. It starts beside a bomber of the raid's near side, close enough to see her crew, and draws away ahead
//     and up without a cut, looking back, until every bomber of her box is in the picture with their trails behind them
//     to the horizon. The eye flies with the raid the whole way, so the aircraft stand and the picture grows.
//  2. The whole sky. From far ahead and far below, over the clouds: the raid as a handful of sparks coming on, each
//     drawing its line across the sky.
// Engine-free: the scene asks for an eye and a look each frame, and the cloud's test and drawings ask the same.

#include "Battle/AirShow.h"

#include <vector>

namespace AirGrand
{
	using AirShow::Vec;

	struct Shot
	{
		Vec Eye, Look;
		double Lens = 50.0; // degrees across
		int Index = -1;     // 0 the armada, 1 the whole sky, -1 none
	};

	class Opening
	{
	public:
		static constexpr double ArmadaLong = 7.5, SkyLong = 3.5;
		static constexpr double HoldLong = 1.1;                   // beside her before it draws away
		static constexpr double Long() { return ArmadaLong + SkyLong; }

		/** The other bomber groups of its side that are in the picture with it: their middles within this many metres of its own,
		 * across the ground and in height. */
		static constexpr double Beside = 4000.0, BesideUp = 900.0;

		/** Chooses the bomber it starts beside and the side it draws away to. Sun: the way toward it. Raid: the group's id.
		 * False where the raid has no bombers in the air to show (the shots stay as they were). */
		bool Begin(const std::vector<AirShow::PlaneOut>& Planes, int Raid, const Vec& Sun, double InCloudTop);
		/** The shot T real seconds after Begin, on the aircraft as they are now. Aspect: the picture's height by its width
		 * between the bars. */
		Shot At(double T, const std::vector<AirShow::PlaneOut>& Planes, double Aspect = 9.0 / 16.0);
		bool Is() const { return Star >= 0; }
		int StarKey() const { return Star; }

	private:
		struct Crowd
		{
			Vec Mid, Ahead, Right;
			std::vector<Vec> At; // each of the raid's bombers
			Vec LeadMid;
			std::vector<Vec> Lead; // and those of its own, biggest group, which pass over the second shot's eye
			Vec StarAt;
			bool bStar = false;
		};
		Crowd Of(const std::vector<AirShow::PlaneOut>& Planes) const;
		/** Whether she is one of those shown: a bomber still flying, of the groups told at Begin. */
		bool Shown(const AirShow::PlaneOut& P) const;
		int Star = -1;
		std::vector<int> Groups; // the raid's own group first, then the other bombers of its side that fly beside it
		double Side = 1.0, EndAcross = 0.4, Span = 30.0, CloudTop = 0.0;
		Vec Sun;
		// (kept: how far out it has to go to hold them all, and where she and the raid were last seen)
		double Out = 0.0;
		Crowd Last;
		bool bLast = false;
		Vec SkyEye;
		bool bSkyEye = false;
	};
}
