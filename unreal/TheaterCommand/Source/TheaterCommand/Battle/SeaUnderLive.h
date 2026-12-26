#pragma once

#include "Battle/SeaUnderTale.h"

#include <map>
#include <vector>

/**
 * THE FILM UNDER THE WATER IN A BATTLE THAT IS BEING FOUGHT (the row "seaunder"). A recorded night is played through once before
 * it is shown, so its windows are known beforehand (SeaUnder::Director, SeaUnderFilm::Attacks). In a battle he commands nobody
 * knows what comes: here the windows are made as things happen, from the show alone, and the rest (the eye, the cuts, the water)
 * is the same as for the others.
 *
 * What is known, and when: a pattern's bursts, as it goes in (the show says when they are due); a shot, as the torpedo leaves its
 * tube; a hit, only by looking ahead: a torpedo whose line crosses a ship's side within Attacks::Chase seconds is gone under for,
 * and where the battle has it miss after all, it runs on under her or past her and the eye comes up again. (The battle books a hit
 * at the first of its own steps after the torpedo is there, so that is when it is awaited: View.)
 *
 * WHO IS FOUND STAYS THE SHOW'S ALONE: the same rules as the other windows (ShipOut::bShown, CrewUp, ClearOfUnheld), asked anew
 * each frame, and the moment one no longer holds the window is over. A torpedo from a boat not found is not among the show's
 * tracks, so it is never seen coming.
 */
namespace SeaUnderFilm
{
	class Living
	{
	public:
		/** The seconds of quiet between two windows that open by themselves; between a boat's shot and her torpedo's hit, and
		 * between two hits; between the windows of the boat he is beside by his own hand; and between two of one kind. */
		static constexpr double Quiet = 25.0, Follows = 2.5, Beside = 3.0, SameKind = 75.0;
		/** All of these are seconds of the picture: a convoy's night cuts hours of open sea away between two of them (Leapt). And each
		 * further window of one kind waits longer than the one before it, by this share of SameKind, to at most Rarest times it: the
		 * twentieth hunt of a night is not the first. */
		static constexpr double Rarer = 0.5, Rarest = 3.5;
		/** The most seconds before the first burst that a pattern is gone under for (one set very deep sinks a minute). */
		static constexpr double LongestFall = 27.0;
		/** Seconds of the bursts' water after the last of them; and after a torpedo that struck nothing. */
		static constexpr double Ebb = 6.5, Missed = 1.6;
		/** The least seconds ahead that a hit has to be seen coming to be gone under for; and the longest step of the battle that a
		 * hit is awaited for (one that goes in greater strides says nothing of when). */
		static constexpr double SeenComing = 3.2, LongestStride = 4.0;

		void Begin(double InClearBy);
		/** The picture has jumped hours ahead (SeaShow::Show::Leap): what was on its way has come and gone, what he has seen is not
		 * forgotten. */
		void Leapt();
		/** Each of the battle's views as the show takes it: its time (the battle steps from view to view). */
		void View(double T);
		/** Each of the show's happenings, as it comes. */
		void Effect(double T, const SeaShow::Fx& E, const SeaShow::Show& Show);
		/** Once a frame, after them. Hand: the boat he is beside by his own hand (-1 none). Plan: every window so far; new ones are
		 * put after the last, and only the last is changed, so that a window's number stays its own. */
		void Step(double T, const SeaShow::Show& Show, int Hand, std::vector<SeaUnder::Window>& Plan);

	private:
		/** Whether a window of this kind may open now, From being its start. */
		bool Room(const SeaUnder::Window& W, int Hand, const std::vector<SeaUnder::Window>& Plan) const;
		/** Whether a torpedo that runs now comes to a ship's side within so many seconds: a hunt is not gone under for then, or her
		 * being struck would be missed for it. */
		static bool Comes(const SeaShow::Show& Show, double Within);
		/** Whether she may be gone under beside now. */
		bool May(const SeaShow::ShipOut& Boat, double T) const;
		/** Whether a boat that nobody has found lies near a place. */
		bool Hidden(const SeaUnder::P3& Near) const;
		/** A torpedo's line and the ships: the first side it comes to, and in how many seconds; false: none within Most. */
		struct Meets { const SeaShow::ShipOut* Her = nullptr; double In = 0.0; SeaUnder::P3 At, Out, Way; double Fast = 15.0; };
		static bool Meeting(const SeaShow::TorpOut& O, const SeaShow::Show& Show, double Most, Meets& Out);
		static void Lie(SeaUnder::Window& W, const SeaShow::ShipOut& Boat);
		/** The battle's first step at or after a moment, and where the side that a line meets then is by that time. */
		double StepAfter(double T) const;
		SeaUnder::P3 By(const Meets& M, double Late) const;
		/** The open window's own business: its end, its torpedo's, her end. */
		void Tend(double T, const SeaShow::Show& Show, SeaUnder::Window& W);

		double ClearBy = 200.0;
		std::vector<SeaUnder::Window> Offers;   // told since the last step
		std::vector<SeaUnder::BoatAt> Boats;
		std::map<int, double> Fired;            // a boat's last salvo
		std::map<int, std::pair<double, int>> Kinds; // when a window of each kind last opened (by the picture's clock), and how many have
		/** A hit told since the last step: her key, where, her side there. */
		struct Struck { int Her = -1; SeaUnder::P3 At, Out; };
		std::vector<Struck> Hits;
		SeaUnder::P3 Goal;                      // where the open strike's hit really was: the picture eases over to it
		bool bGoal = false;
		double Stepped = 0.0;
		double Now = 0.0;                       // this step's battle time
		double Seen = 0.0, Ended = -1.0e9;      // the picture's clock, and what it said while the last window was open
		double Viewed = 0.0, Stride = 0.0;      // the last view's time, and the time from the one before to it
	};
}
