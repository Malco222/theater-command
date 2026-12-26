#pragma once

#include "Battle/SeaAboard.h"
#include "Battle/SeaLiveEye.h"
#include "Battle/SeaRush.h"

#include <functional>
#include <vector>

/**
 * How a sea battle he commands opens (release 2, the row "seaopening" over "seaaboard" and "crewstations"; Battle/SEA-GRAND.md,
 * "The alarm"; the owner, 25 December 2026: "make it realistic and cinimatic feeling", and of the ships' alarm at a battle's
 * start: "Use greyhound movie for inspiration"). He presses BEGIN; a second later the gong rings, and for a quarter of a minute
 * he is aboard his flagship: her men at ease jump up, they run along her decks and up her ladders, and at a gun they pull their
 * helmets on. Three pictures and clean cuts; any key of his ends it (SeaAdmiral::Desk::OpensOnFilm), and he has the command.
 *
 * Nobody is placed for the camera. The men go where Battle/ShipCrewStations sends them, and this looks some seconds ahead at where
 * they will be (ShipCrew::Fleet::Foresee) to choose where to stand: for the first two pictures among the places Battle/SeaRush
 * knows on her, for the last among those Battle/SeaAboard knows at her guns, at a gun whose men arrive while it is filmed. Where
 * no gun of hers makes a picture (Arizona's single machine guns, a man to each), the last is of the run again, from elsewhere.
 * What finds nothing worth showing is left out, and where the first picture is wanting there is no opening.
 *
 * It looks for a picture while the one before it runs, a place or two a frame, so nothing stands still at the cut. Plain C++, no
 * engine: Tools/sea_aboard/opening_test.cpp films it aboard every ship.
 */
namespace SeaOpening
{
	using FreeEye::Vec;

	enum class Part
	{
		Ease, // off watch about her deck, and the gong
		Rush, // along her decks and up her ladders
		Guns, // at a gun, their helmets on
		More, // or, where that is not to be had, those who are still on their way
		Count
	};
	const char* NameOf(Part What);

	/** The gong, seconds after he pressed BEGIN: ShipAlarm::Watch rings it, and ASeaBattle::TellCrews calls the men. */
	inline constexpr double GongAt = 1.0;
	/** How long each picture stands, seconds. */
	inline constexpr double Stands[static_cast<int>(Part::Count)] = { 4.5, 4.75, 5.5, 5.0 };

	class Film
	{
	public:
		/** The ship of that key as she is drawn now (SeaAboard::Men::Of). */
		std::function<bool(int Key, SeaAboard::Her& Out)> Of;
		/** Where the sun stands (SeaDirector::Director). */
		double SunFrom = 0.0, SunUp = 45.0;
		bool bSun = false;

		/** The opening card stands, and he has not pressed BEGIN: a place a frame is looked at for the first picture, and all of
		 * them again and again, for her men go about. */
		void Waits(int Key, double RealDt);
		/** He has pressed it. False: nothing to show aboard her. */
		bool Begin(int Key);
		/** This frame's picture. False: it is over, and Out is as it was. */
		bool Frame(double RealDt, SeaLiveEye::Shot& Out);
		void Leave();

		bool Rolling() const { return bRolling; }
		/** The last picture has stood its time by the next frame. */
		bool Ends(double RealDt) const { return bRolling && !bNext && T + RealDt >= For; }
		Part Showing() const { return Now.What; }
		/** The ship it is aboard of, -1 none; the gun of hers it stands beside, 0 none. */
		int On() const { return bRolling ? Ship : -1; }
		int AtGun() const { return bRolling && Now.What == Part::Guns ? Now.Stand.Gun : 0; }
		/** Seconds since the last cut. */
		double Age() const { return T; }

	private:
		/** One picture of the film. */
		struct Take
		{
			Part What = Part::Ease;
			SeaRush::Shot From;             // all the others
			SeaDirector::Aboard::Stand Stand; // Guns
			double Worth = 0.0;
			Vec Eye;
			double Yaw = 0.0; // (the way it looks at its middle)
		};
		/** Looking for one: her men as they will be while it stands, and how far through the places it has come. */
		struct Search
		{
			Part What = Part::Ease;
			SeaRush::Crew Then;
			std::vector<std::pair<double, int>> Tries; // (what it is hoped to be worth, the best first; a place's number or a gun's)
			size_t Next = 0;
			Take Best;
			bool bOn = false;
		};
		/** In: seconds from now until its picture opens. False: there is nothing to look among. */
		bool Begins(const SeaAboard::Her& Her, Part What, double In);
		/** So many places more. True: through. */
		bool Looks(const SeaAboard::Her& Her, int Many);
		Vec SunOn(const SeaAboard::Her& Her) const;

		int Ship = -1;
		bool bRolling = false, bCut = false;
		/** A picture follows this one, or is still looked for. */
		bool bNext = false;
		Take Now;
		Search Seek;
		double T = 0.0, For = 0.0; // (of this picture)
		double Real = 0.0;         // (since he pressed BEGIN)
		double Waited = 1.0e9;     // (since the last look all round, the card up)
		std::vector<double> Worths; // (what each place was worth to the first picture then)
		unsigned Turn = 0;
		SeaDirector::Aboard::Frame Deck;
	};
}
