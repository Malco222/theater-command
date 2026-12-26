// The rough air a formation flies through, and what a shell bursting close by does to it (release 2, the Battle rules card's
// row "flyRoughAir", "Rough air and close bursts rock the planes"; AIR-SCENE.md item 211; Brian, 25 and 26 December 2026:
// "make it realistic and cinimatic feeling", "make it more realistic, and dramatic battles").
//
// The flight core flies each aircraft as if the air stood still: forty-eight bombers go by as on rails, and a heavy shell
// bursting twenty metres off a wing leaves it level. Here, laid over what the core has flown, for the drawing alone:
//  - The gusts. Rising and sinking air stands in the sky and the aircraft fly through it, so one lifts where the one before
//    her has just lifted, and it runs through a formation as a swell under boats. The wing that meets the rising air first
//    comes up. Rougher at the clouds' tops, smoother high over them.
//  - Each pilot at his wheel: no two hold their place alike. A slow drift of about a metre, a wing that dips and is picked up.
//    On her bomb run, the doors open, she is held steadier: half of it.
//  - A burst close by, and an aircraft blowing apart near: she is thrown off it, the wing over it comes up, and it is
//    fought back level in some seconds.
// None of it is in the flight core: what the rules count, who hits whom, how far apart they fly and where they go are as they
// were, and all of it together is never more than OffMost. One falling, one on the ground and one low over the sea or the
// land has none. What is drawn on an aircraft goes with it (Carry): her guns' flashes, her smoke, the strikes on her.
// Plain C++, for Unreal and the tests alike.
#pragma once

#include "Battle/AirShow.h"

#include <functional>
#include <map>
#include <vector>

class AirRough
{
public:
	/** The most a bomber is lifted or sunk by the gusts, and shifted by her pilot's hands, metres; rolled by both, degrees. */
	static constexpr double HeaveMost = 1.9, DriftMost = 1.1, RollMost = 6.5;
	/** A heavy shell's burst rocks an aircraft whose middle is so near, metres; an aircraft blowing apart, so near. */
	static constexpr double BurstReach = 75.0, BlastReach = 160.0;
	/** The most one of them throws her (metres, degrees of roll), and how soon she is at the farthest of it (air seconds). */
	static constexpr double ThrowMost = 2.2, TipMost = 20.0, ThrowS = 0.55;
	/** And all of it together: never farther off her place than this, metres, nor more off her level, degrees. */
	static constexpr double OffMost = 2.6, BankMost = 18.0;
	/** Under this height over the ground there is none of it, over the other all (metres). */
	static constexpr double LowNone = 80.0, LowAll = 300.0;

	/** What is laid over an aircraft: metres along her nose, to her right and up; degrees nose up, nose right, right wing down. */
	struct Rock
	{
		double Ahead = 0.0, Right = 0.0, Up = 0.0;
		double Pitch = 0.0, Yaw = 0.0, Bank = 0.0;
	};

	/** The clouds' deck, metres (no deck: 0). */
	void SetDeck(double InBase, double InTop) { Base = InBase; Top = InTop; }
	/** A frame: the aircraft where the core has them, this frame's effects, the air clock, the ground's height under a place
	 * (none: 0). */
	void Step(const std::vector<AirShow::PlaneOut>& Planes, const std::vector<AirShow::Fx>& Effects, double AirT, const std::function<double(double, double)>& Ground);
	/** What is laid over this aircraft now (none: nothing). */
	const Rock* Of(int Key) const;
	/** Where an aircraft is drawn and how she stands: as the core has her, and with what is laid over her (none: as the core has her). */
	struct Pose
	{
		AirShow::Vec At;
		double Heading = 0.0, Pitch = 0.0, Bank = 0.0;
	};
	Pose Laid(const AirShow::PlaneOut& P) const;
	/** Where an effect of this frame that belongs to an aircraft is, carried along with her as she is drawn; any other where it was. */
	AirShow::Vec Carry(const AirShow::Fx& E) const;
	/** For the log and the tests: how many times a burst or a blast has thrown an aircraft. */
	int Throws = 0;

private:
	struct Kick
	{
		double At = 0.0;                     // when it burst, on the air clock
		double Ahead = 0.0, Right = 0.0, Up = 0.0, Pitch = 0.0, Bank = 0.0;
	};
	struct Rider
	{
		double Share = 0.0;                  // how much of it she has, 0 to 1: eased, so that none comes or goes at once
		double Seen = 0.0;
		std::vector<Kick> Kicks;
		Rock Now;
		AirShow::Vec At, F, R, U;            // where the core has her, and her own ways
	};
	std::map<int, Rider> Riders;
	double Base = 0.0, Top = 0.0, Was = -1.0;
	void Throw(const AirShow::Vec& At, double Reach, double Most, const std::vector<AirShow::PlaneOut>& Planes, double AirT, int But);
};
