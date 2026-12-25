#pragma once

#include "Battle/FreeEye.h"
#include "Battle/SeaShow.h"

#include <cstdint>
#include <vector>

/**
 * What makes a sea battle feel big, besides where the camera stands (release 2, the row "seagrand"; Battle/SEA-GRAND.md; the
 * owner, 25 December 2026: "i want the air battles to be grand and epic feeling", "do the same for land battles and sea
 * battles", "make it realistic and cinimatic feeling"). The shots are SeaDirector's (Director::bGrand). Here:
 *
 * Body, the man behind the camera. A broadside, a shell in the water, a torpedo's blow shakes him when its sound reaches him
 * and not when he sees it, by how much went off and how far away: a battleship's guns 40 m off knock the picture about, the
 * same guns on the horizon only make it tremble, seconds after their flash.
 *
 * HourOf, when the battle is fought: a low sun more often than not, which puts ships black on the light and their guns' fire
 * bright on their sides.
 *
 * Plain C++, no engine: Tools/sea_grand holds it.
 */
namespace SeaGrand
{
	using FreeEye::Vec;

	/** Metres a second. */
	inline constexpr double Sound = 343.0;

	/** The camera's turn off where it is pointed, degrees: up, to the right, over to the right. */
	struct Jolt
	{
		double Pitch = 0.0, Yaw = 0.0, Roll = 0.0;
	};

	/** The kilograms of explosive that would shake the air as much as this did; 0 for what shakes nothing. */
	double ChargeOf(const SeaShow::Fx& Effect);
	/** The most it turns the camera, degrees, for a charge so far away (metres). */
	double KnockOf(double Charge, double Metres);

	class Body
	{
	public:
		/** What went off this frame, before the scene spends it. */
		void Hear(const std::vector<SeaShow::Fx>& Effects, double BattleT);
		/** The camera's own turn this frame. Eye: where it stands on the board. RealDt: seconds since the last frame, as the
		 * watcher counts them (the sound comes by the battle's clock, the shaking dies by his). Lens: degrees across; a long
		 * lens never swings by more of its picture than a wide one. Strength: 1 in the film, less in his own view, 0 none. */
		Jolt Feel(const Vec& Eye, double BattleT, double RealDt, double Lens, double Strength);
		/** Nothing is left of what went before (the battle skipped on). */
		void Still();
		/** Blows on their way or still shaking him. */
		int Count() const { return static_cast<int>(Blows.size()); }

	private:
		struct Blow
		{
			Vec At;
			double T = 0.0, Charge = 0.0, Knock = 0.0;
			/** Real seconds since it reached him; below 0, on its way. */
			double Age = -1.0;
			/** Its own wobble, 0 to 1. */
			double Seed = 0.0;
		};
		std::vector<Blow> Blows;
		/** Where he stood last. */
		Vec Stood;
		double Breath = 0.0, LastT = 0.0;
		unsigned Count_ = 0;
	};

	/** The sun's lamp over what it is by a high sun: a low one shines through so much air that it loses half its light and more
	 * (the engine's own air takes it), and the eye makes up for some of that. 1 from 12 degrees up. */
	double KeyOf(double SunUp);
	/** The sky's lamp over what it is by a high sun: against a low one a ship's near side has only the sky to see her by, and the
	 * eye opens to it, so that she stands there as steel and not as a hole cut out of the light. 1 from 24 degrees up. */
	double FillOf(double SunUp);

	/** Battle seconds a real second in the filmed quiet minutes before the first shot (SeaLive::Action::Stroll): at eight, the
	 * desk's own hurry, forty thousand tons go by like a speedboat. */
	inline constexpr double Stroll = 1.0;

	/** The lowest the sun stands over a grand battle, degrees. */
	inline constexpr double LeastSun = 6.0;
	/** The hour of the day (local sun time, 5 to 19) a battle of this seed is fought at, at a latitude and in a month (0 January):
	 * in about six battles of ten the sun is low (6 to 16 degrees), in the morning or in the evening; in the others it stands
	 * where it may between 8 and 16 hours. Where it never climbs that high, noon. */
	double HourOf(uint64_t Seed, double Latitude, int Month0);
}
